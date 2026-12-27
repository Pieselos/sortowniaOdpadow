#include "belt.h"
#include "ipc.h"
#include "logger.h"
#include <errno.h>  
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