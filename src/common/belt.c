#include "belt.h"
#include "ipc.h"
#include "logger.h"
#include <errno.h>  
#include <limits.h>
#include <stddef.h> 


typedef enum BeltSemIndex {
    BELT_SEM_MUTEX,
    BELT_SEM_ITEMS,
    BELT_SEM_SPACE,
    BELT_SEM_COUNT
} BeltSemIndex;

void belt_handle_reset(BeltHandle *belt) {
    if (belt == NULL) {
        return;
    }
    belt->shm.id = -1;
    belt->shm.ptr = NULL;
    belt->shm.size = 0;
    belt->sem.id = -1;
    belt->sem.count = 0;
    belt->buf = NULL;
}

int belt_create(BeltHandle *belt, key_t key, int capacity, int max_vol, int max_mass){
    if(belt == NULL || key == (key_t)-1 || capacity <= 0 || max_vol < 0 || max_mass < 0){
        errno = EINVAL;
        return -1;       
    }
    belt_handle_reset(belt);
    size_t shm_size = sizeof(BeltBuffer) + (size_t)capacity * sizeof(WasteItem);
    if(shm_create(&(belt->shm), key, shm_size) == -1){
        log_pwarn("Cannot create belt");
        return -1;
    }
    if(sem_create(&(belt->sem), key, BELT_SEM_COUNT) == -1){
        int saved_errno = errno;
        log_pwarn("Cannot create belt");
        shm_destroy(&(belt->shm));
        errno = saved_errno;
        return -1;
    }

    if(sem_setval(&belt->sem, BELT_SEM_MUTEX, 1) == -1 ||
       sem_setval(&belt->sem, BELT_SEM_ITEMS, 0) == -1 ||
       sem_setval(&belt->sem, BELT_SEM_SPACE, 0) == -1){
        int saved_errno = errno;
        log_pwarn("Cannot create belt");
        shm_destroy(&(belt->shm));
        sem_destroy(&(belt->sem));
        errno = saved_errno;
        return -1;
    } 

    belt->buf = (BeltBuffer *)belt->shm.ptr;
    belt->buf->capacity = capacity;
    belt->buf->max_vol  = max_vol;
    belt->buf->max_mass = max_mass; 
    // tail, head, etc. are already 0
    return 0;
} 

int belt_connect(BeltHandle *belt, int shm_id, int sem_id){
    if(belt == NULL || shm_id < 0 || sem_id < 0){
        errno = EINVAL;
        return -1;
    }
    
    belt_handle_reset(belt);

    if(shm_connect_id(&(belt->shm), shm_id) == -1){
        log_pwarn("Cannot connect to belt");
        return -1;
    }
    
    if(sem_connect_id(&(belt->sem),sem_id) == -1){
        int saved_errno = errno;
        log_pwarn("Cannot connect to belt");
        shm_disconnect(&(belt->shm));
        errno = saved_errno;
        return -1;
    }

    if(belt->shm.size < sizeof(BeltBuffer) || belt->sem.count < BELT_SEM_COUNT){
        shm_disconnect(&(belt->shm));
        belt_handle_reset(belt);
        errno = EINVAL;
        return -1;
    }

    belt->buf = (BeltBuffer *)belt->shm.ptr;
    return 0;
}

int belt_disconnect(BeltHandle *belt){
    if(belt == NULL){
        errno = EINVAL;
        return -1;
    }
    int status = shm_disconnect(&belt->shm);
    int saved_errno = errno;
    belt_handle_reset(belt);
    if(status == -1){
        errno = saved_errno;
    }
    return status;
}

int belt_destroy(BeltHandle *belt){
    if(belt == NULL){
        errno = EINVAL;
        return -1;
    }
    int status = 0;
    int saved_errno = 0;

    if(shm_destroy(&belt->shm) == -1){
        status = -1;
        saved_errno = errno;
    }
    if(sem_destroy(&belt->sem) == -1){
        if(status == 0){
            saved_errno = errno;
        }
        status = -1;
    }

    belt_handle_reset(belt);
    if(status == -1){
        errno = saved_errno;
    }
    return status;
}

/**
 * @brief Checks whether item fits within the belt's slot, volume, and mass limits.
 * @note Must be called while holding BELT_SEM_MUTEX.
 */
static bool belt_can_push(const BeltBuffer *buffer, const WasteItem item){
    if(buffer == NULL){
        return false;
    }
    WasteSpec const *spec =  waste_get_spec(item.type);
    if(spec == NULL){
        return false;
    }
    if(buffer->capacity > buffer->count && 
    (buffer->max_mass == 0 || buffer->curr_mass + spec->m <= buffer->max_mass )&&
    (buffer->max_vol == 0 || buffer->curr_vol + spec->v <= buffer->max_vol)
    ) {
        return true;
    }
    return false;
} 

int belt_push(BeltHandle *belt, WasteItem item){
    if(belt == NULL || belt->buf == NULL){
        errno = EINVAL;
        return -1;
    }
    const WasteSpec* item_spec = waste_get_spec(item.type);
    if(item_spec == NULL || item.driver_id < 0){
        log_warn("Item of unknown type or owner cannot be pushed.");
        errno = EINVAL;
        return -1;
    } 
    BeltBuffer *buff = belt->buf;

    if((buff->max_vol > 0 && buff->max_vol < item_spec->v) ||
    (buff->max_mass > 0 && buff->max_mass < item_spec->m)
    ){
        log_warn("Waste item is too big for this belt");
        errno = EINVAL;
        return -1;
    }

    sem_struct *ptr_belt_sem = &(belt->sem);
    while (true){
        if( sem_down(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO) == -1){
            return -1;
        }
        if(buff->closed){
            if(sem_up(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO) == -1){
                return -1;
            }
            errno = EPIPE;
            return -1;
        }
        if(!belt_can_push(buff, item)){
            buff->waiting_producers++;
            if(sem_up(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO) == -1){
                buff->waiting_producers--;
                return -1;
            }
            if(sem_down(ptr_belt_sem, BELT_SEM_SPACE, 0) == -1){
                int saved_errno = errno;
                int locked;
                // Cleanup after failure. Waiting for mutex to make sure cleanup is done. 
                while ((locked = sem_down(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO)) == -1 &&
                errno == EINTR) {}
                if(locked == 0){
                    if (buff->waiting_producers > 0){
                        buff->waiting_producers--;
                    }else{
                        // Worker probably already got something off belt space is avalable.
                        // If 1 we clean up. if 0 it is already clean we go on.
                        sem_down(ptr_belt_sem, BELT_SEM_SPACE, IPC_NOWAIT);
                    }
                    sem_up(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO);
                }
                errno = saved_errno;
                return -1;
            }
            continue;
        }
        buff->items[buff->tail] = item;
        buff->tail = (buff->tail + 1) % buff->capacity;
        buff->count++;
        buff->curr_vol += item_spec->v;
        buff->curr_mass += item_spec->m;
        // Nothing to clean up. If those fail probably whole sem is down.
        if(sem_up(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO) == -1){
            return -1;
        }
        if(sem_up(ptr_belt_sem, BELT_SEM_ITEMS, 0) == -1){
            return -1;
        }
        return 0;        
    }    
}

int belt_pop(BeltHandle *belt, WasteItem *out){
    if(belt == NULL || out == NULL || belt->buf == NULL){
        errno = EINVAL;
        return -1;
    }
    
    sem_struct *ptr_belt_sem = &(belt->sem);
    BeltBuffer *buff = belt->buf;

    while (true)
    {
        if(sem_down(ptr_belt_sem, BELT_SEM_ITEMS, 0) == -1){
            return -1;
        }
        if(sem_down(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO) == -1){
            int saved_errno = errno;
            sem_up(ptr_belt_sem, BELT_SEM_ITEMS, 0);
            errno = saved_errno;
            return -1;
        }
        if(buff->count == 0 && buff->closed){
            // Work is done
            sem_up(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO);
            return 0;
        }
        if(buff->count == 0 && !buff->closed){
            // False wake-up 
            sem_up(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO);
            continue;
        }

        buff->count--;
        WasteItem item = buff->items[buff->head];
        buff->head = (buff->head + 1) % buff->capacity;
        const WasteSpec *itemSpec = waste_get_spec(item.type);
        if(itemSpec == NULL){
            log_warn("Popped waste of unknown type");
            bool wake_producer = false;
            if(buff->waiting_producers > 0){
                wake_producer = true;
                buff->waiting_producers--;
            }
            sem_up(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO);
            if(wake_producer){
                sem_up(ptr_belt_sem, BELT_SEM_SPACE, 0);
            }
            errno = EINVAL;
            return -1;
        }
        buff->curr_mass -= itemSpec->m;
        buff->curr_vol -= itemSpec->v;
        bool wake_producer = false;
        if(buff->waiting_producers > 0){
            buff->waiting_producers--;
            wake_producer = true;
        }
        sem_up(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO);
        if(wake_producer){
            sem_up(ptr_belt_sem, BELT_SEM_SPACE, 0);
        }
        *out = item;
        return 1;
    }
    
}

int belt_close(BeltHandle *belt, int consumer_count) {
    if (belt == NULL || belt->buf == NULL || consumer_count < 0 || consumer_count > SHRT_MAX) {
        errno = EINVAL;
        return -1;
    }

    sem_struct *ptr_belt_sem = &(belt->sem);
    while (sem_down(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO) == -1) {
        if (errno != EINTR) {
            return -1;
        }
    }

    bool already_closed = belt->buf->closed;
    belt->buf->closed = true;
    int producers_to_wake = belt->buf->waiting_producers;
    belt->buf->waiting_producers = 0;

    if (sem_up(ptr_belt_sem, BELT_SEM_MUTEX, SEM_UNDO) == -1) {
        return -1;
    }

    int status = 0;
    int saved_errno = 0;

    if (!already_closed && consumer_count > 0) {
        if (sem_op(ptr_belt_sem, BELT_SEM_ITEMS, (short)consumer_count, 0) == -1) {
            status = -1;
            saved_errno = errno;
        }
    }

    if (producers_to_wake > 0) {
        if (sem_op(ptr_belt_sem, BELT_SEM_SPACE, (short)producers_to_wake, 0) == -1) {
            if (status == 0) {
                saved_errno = errno;
            }
            status = -1;
        }
    }

    if (status == -1) {
        errno = saved_errno;
    }
    return status;
}


