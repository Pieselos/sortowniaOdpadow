#include "state.h"
#include "logger.h"
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

typedef enum StateSemIndex {
    STATE_SEM_MUTEX,
    STATE_SEM_HALL,
    STATE_SEM_UNLOAD,
    STATE_SEM_COUNT
} StateSemIndex;

void state_handle_reset(StateHandle *handle) {
    if(handle == NULL){
        return;
    }
    handle->sem.count = 0;
    handle->sem.id = -1;
    handle->shm.id = -1;
    handle->shm.ptr = NULL;
    handle->shm.size = 0;
    handle->state = NULL;
}

int state_create(StateHandle *handle, key_t key, const SimConfig *cfg) {
    if(handle == NULL || key == (key_t)-1 || cfg == NULL || cfg->truck_count <= 0){
        errno = EINVAL;
        return -1;
    }
    state_handle_reset(handle);
    sem_struct handle_sem;
    if(sem_create(&handle_sem, key, STATE_SEM_COUNT) == -1){
        
        log_pwarn("Cannot create sem for shared state");
        return -1;
    }
    if(sem_setval(&handle_sem, STATE_SEM_MUTEX, 1) == -1 ||
    sem_setval(&handle_sem, STATE_SEM_HALL, HALL_MAX_TRUCKS) == -1 ||
    sem_setval(&handle_sem, STATE_SEM_UNLOAD, 1) == -1){
        int saved_errno = errno;
        log_pwarn("Cannot initialize sem values of shared state");
        sem_destroy(&handle_sem);
        errno = saved_errno;
        return -1;
    }
    size_t handle_shm_size = sizeof(SharedState) + cfg->truck_count*sizeof(DriverState);
    shm_struct handle_shm;
    if(shm_create(&handle_shm, key, handle_shm_size) == -1){
        int saved_errno = errno;
        log_pwarn("Cannot create shm for shared state");
        sem_destroy(&handle_sem);
        errno = saved_errno;
        return -1;
    }
    
    SharedState *st = (SharedState *)handle_shm.ptr;
    st->cfg = *cfg;
    st->belt1_shm_id = -1;
    st->belt1_sem_id = -1;
    st->belt2_shm_id = -1;
    st->belt2_sem_id = -1;
    st->kasa_mq_name[0] = '\0';
    st->kasa_settle_sem_id = -1;

    st->sortownia_pid = getpid();
    st->kasa_pid = (pid_t)-1;
    for (int i = 0; i < SORTER_COUNT; i++) {
        st->pracownik_pids[i] = (pid_t)-1;
    }
    st->pracownik_p4_pid = (pid_t)-1;
    st->unloading_truck_pid = (pid_t)-1;

    st->stop_deliveries = false;
    st->p4_away = false;
    st->active_trucks = cfg->truck_count;
    st->hall_trucks = 0;
    st->truck_count = cfg->truck_count;

    for (int i = 0; i < cfg->truck_count; i++) {
        st->drivers[i].id = i;
        st->drivers[i].pid = (pid_t)-1;
        st->drivers[i].cash_grosze = 0;
        st->drivers[i].balance_grosze = 0;
        st->drivers[i].last_midday_day = 0;
        st->drivers[i].last_endday_day = 0;
        st->drivers[i].contract_active = true;
    }

    handle->sem = handle_sem;
    handle->shm = handle_shm;
    handle->state = st;
    return 0;
}

int state_connect(StateHandle *handle, int shm_id, int sem_id) {
    if(handle == NULL || shm_id < 0 || sem_id < 0){
        errno = EINVAL;
        return -1;
    }
    state_handle_reset(handle);
    sem_struct handle_sem;
    if(sem_connect_id(&handle_sem, sem_id) == -1){
        log_pwarn("Cannot connect sem to shared state");
        return -1;
    }
    shm_struct handle_shm;
    if(shm_connect_id(&handle_shm, shm_id) == -1){
        log_pwarn("Cannot connect shm to shared state");
        return -1;
    }
    SharedState *st = (SharedState *)handle_shm.ptr;
    if (handle_sem.count < STATE_SEM_COUNT ||
     handle_shm.size < sizeof(SharedState) ||
     st->truck_count <= 0 ||
     handle_shm.size < sizeof(SharedState) + (size_t)st->truck_count * sizeof(DriverState)) 
    {
        log_warn("Shared state IPC mismatch (shm_id=%d, size=%zu, sem_id=%d, sem_count=%d)",
         shm_id, handle_shm.size, sem_id, handle_sem.count);
        shm_disconnect(&handle_shm);
        errno = EINVAL;
        return -1;
    }
    handle->sem = handle_sem;
    handle->shm = handle_shm;
    handle->state = (SharedState*)handle->shm.ptr;
    return 0;
}

static int read_env_nonneg_int(const char *name, int *out) {
    const char *val = getenv(name);
    if (val == NULL || *val == '\0') {
        errno = EINVAL;
        return -1;
    }

    errno = 0;
    char *endptr = NULL;
    long parsed = strtol(val, &endptr, 10);
    if (errno != 0 || *endptr != '\0' || parsed < 0 || parsed > INT_MAX) {
        errno = EINVAL;
        return -1;
    }

    *out = (int)parsed;
    return 0;
}

int state_export_env(const StateHandle *handle) {
    if (handle == NULL || handle->shm.id < 0 || handle->sem.id < 0) {
        errno = EINVAL;
        return -1;
    }

    char buf[32];
    snprintf(buf, sizeof(buf), "%d", handle->shm.id);
    if (setenv("STATE_SHM_ID", buf, 1) == -1) {
        log_pwarn("Cannot export STATE_SHM_ID env");
        return -1;
    }

    snprintf(buf, sizeof(buf), "%d", handle->sem.id);
    if (setenv("STATE_SEM_ID", buf, 1) == -1) {
        log_pwarn("Cannot export STATE_SEM_ID env");
        return -1;
    }
    return 0;
}

int state_connect_from_env(StateHandle *handle) {
    if (handle == NULL) {
        errno = EINVAL;
        return -1;
    }

    int shm_id = -1;
    int sem_id = -1;
    if (read_env_nonneg_int("STATE_SHM_ID", &shm_id) == -1 ||
        read_env_nonneg_int("STATE_SEM_ID", &sem_id) == -1) {
        log_warn("Missing or invalid STATE_SHM_ID / STATE_SEM_ID env");
        errno = EINVAL;
        return -1;
    }

    return state_connect(handle, shm_id, sem_id);
}

int state_disconnect(StateHandle *handle) {
    if(handle == NULL){
        errno = EINVAL;
        return -1;
    }
    if(shm_disconnect(&(handle->shm)) == -1){
        log_pwarn("Cannot disconnect shm from stared state handle");
        state_handle_reset(handle);
        return -1;
    }
    state_handle_reset(handle);
    return 0;
}



int state_destroy(StateHandle *handle) {
    if(handle == NULL){
            errno = EINVAL;
            return -1;
    }
    int status = 0;
    if(shm_destroy(&(handle->shm)) == -1){
        log_pwarn("Could not destroy shm for shared state");
        status = -1;
    }
    if(sem_destroy(&(handle->sem)) == -1){
        log_pwarn("Could not destroy sem for shared state");
        status = -1;
    }
    state_handle_reset(handle);
    return status;
}

int state_lock(StateHandle *handle) {
    
    if(handle == NULL){
            errno = EINVAL;
            return -1;
    }
    
    while (sem_down(&(handle->sem), STATE_SEM_MUTEX, SEM_UNDO) == -1) {
        if (errno != EINTR) {
            return -1;
        }
    }
    return 0;
}

int state_unlock(StateHandle *handle) {
    if(handle == NULL){
            errno = EINVAL;
            return -1;
    }
    if (sem_up(&(handle->sem), STATE_SEM_MUTEX, SEM_UNDO) == -1){
        return -1;
    }
    return 0;
}

int hall_enter(StateHandle *handle) {
    if(handle == NULL || handle->state == NULL){
            errno = EINVAL;
            return -1;
    } 
    sem_struct* ptr_handle_sem = &(handle->sem);
    if(sem_down(ptr_handle_sem, STATE_SEM_HALL, SEM_UNDO) == -1){
        return -1;
    }
    if(state_lock(handle) == -1){
        int saved_errno = errno;
        sem_up(ptr_handle_sem, STATE_SEM_HALL, SEM_UNDO);
        errno = saved_errno;
        return -1;
    }
    handle->state->hall_trucks++;
    if (state_unlock(handle) == -1){
        return -1;
    }
    return 0;
}

int hall_leave(StateHandle *handle) {
    if (handle == NULL || handle->state == NULL) {
        errno = EINVAL;
        return -1;
    }

    int status = 0;
    int saved_errno = 0;

    if (state_lock(handle) == 0) {
        if (handle->state->hall_trucks > 0) {
            handle->state->hall_trucks--;
        }
        if (state_unlock(handle) == -1) {
            status = -1;
            saved_errno = errno;
        }
    } else {
        status = -1;
        saved_errno = errno;
    }

    if (sem_up(&(handle->sem), STATE_SEM_HALL, SEM_UNDO) == -1) {
        if (status == 0) {
            saved_errno = errno;
        }
        status = -1;
    }

    if (status == -1) {
        errno = saved_errno;
    }
    return status;
}

int hall_start_unload(StateHandle *handle, pid_t truck_pid) {
    if (handle == NULL || handle->state == NULL || truck_pid <= 0) {
        errno = EINVAL;
        return -1;
    }
    sem_struct *ptr_handle_sem = &(handle->sem);
    if(sem_down(ptr_handle_sem, STATE_SEM_UNLOAD, SEM_UNDO) == -1){
        return -1;
    }
    if(state_lock(handle) == -1){
        int saved_errno = errno;
        sem_up(ptr_handle_sem, STATE_SEM_UNLOAD, SEM_UNDO);
        errno = saved_errno;
        return -1;
    }
    handle->state->unloading_truck_pid = truck_pid;
    if(state_unlock(handle) == -1){
        return -1;
    }
    return 0;
}

int hall_finish_unload(StateHandle *handle) {
    if (handle == NULL || handle->state == NULL) {
        errno = EINVAL;
        return -1;
    }

    int status = 0;
    int saved_errno = 0;

    if (state_lock(handle) == 0) {
        handle->state->unloading_truck_pid = (pid_t)-1;
        if (state_unlock(handle) == -1) {
            status = -1;
            saved_errno = errno;
        }
    } else {
        status = -1;
        saved_errno = errno;
    }

    if (sem_up(&(handle->sem), STATE_SEM_UNLOAD, SEM_UNDO) == -1) {
        if (status == 0) {
            saved_errno = errno;
        }
        status = -1;
    }

    if (status == -1) {
        errno = saved_errno;
    }
    return status;
}
