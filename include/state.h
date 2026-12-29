#pragma once

#include <stdbool.h>
#include <sys/types.h>
#include "config.h"
#include "ipc.h"
#include "sortownia.h"
#include "types.h"

/**
 * @brief Global simulation state stored in a single System V shared memory segment.
 *
 * Read-only configuration and IPC identifiers are initialized once by the parent process
 * before spawning workers. Mutable runtime fields and the drivers[] array are synchronized
 * via STATE_SEM_MUTEX (state_lock / state_unlock).
 */
typedef struct SharedState {
    /* Read-only simulation configuration (set once at startup) */
    SimConfig cfg;

    /* IPC identifiers for belts and cashier queue (set once at startup) */
    int belt1_shm_id;
    int belt1_sem_id;
    int belt2_shm_id;
    int belt2_sem_id;
    char kasa_mq_name[MQ_NAME_LEN];
    int kasa_settle_sem_id;

    /* Process PIDs for signal routing (signals 1, 2, 3) */
    pid_t sortownia_pid;
    pid_t kasa_pid;
    pid_t pracownik_pids[SORTER_COUNT];
    pid_t pracownik_p4_pid;
    pid_t unloading_truck_pid; /* PID of truck currently unloading at belt 1, or -1 */

    /* Runtime flags and counters (guarded by STATE_SEM_MUTEX) */
    bool stop_deliveries;      /* true after signal 3 / end of simulation */
    bool p4_away;              /* true while P4 is out transporting hazardous waste */
    int active_trucks;         /* number of trucks with active contracts */
    int hall_trucks;           /* current number of trucks inside the unloading hall (0..HALL_MAX_TRUCKS) */

    /* Dynamic array of driver states (flexible array member, length = truck_count) */
    int truck_count;
    DriverState drivers[];
} SharedState;

/**
 * @brief Process-local handle to SharedState (SHM + System V semaphore set for mutex and hall).
 */
typedef struct StateHandle {
    shm_struct shm;
    sem_struct sem;
    SharedState *state;
} StateHandle;

/**
 * @brief Resets StateHandle fields to safe uninitialized values (-1, NULL, 0).
 */
void state_handle_reset(StateHandle *handle);

/**
 * @brief Creates the SharedState SHM segment and SysV semaphore set (parent process).
 * @param handle Output pointer to StateHandle to initialize.
 * @param key IPC key (e.g. IPC_PRIVATE or result of ftok()).
 * @param cfg Simulation configuration (must have truck_count > 0).
 * @return 0 on success, or -1 on error (sets errno and cleans up partially created resources).
 */
int state_create(StateHandle *handle, key_t key, const SimConfig *cfg);

/**
 * @brief Connects a child process to an existing SharedState by its SHM and semaphore IDs.
 * @param handle Output pointer to StateHandle to initialize.
 * @param shm_id Existing SHM segment ID.
 * @param sem_id Existing SysV semaphore set ID.
 * @return 0 on success, or -1 on error (sets errno).
 */
int state_connect(StateHandle *handle, int shm_id, int sem_id);

/**
 * @brief Exports SharedState IPC IDs to STATE_SHM_ID and STATE_SEM_ID env vars (parent process).
 * @param handle Pointer to an initialized StateHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int state_export_env(const StateHandle *handle);

/**
 * @brief Connects a child process to SharedState using STATE_SHM_ID and STATE_SEM_ID env vars.
 * @param handle Output pointer to StateHandle to initialize.
 * @return 0 on success, or -1 on error (sets errno).
 */
int state_connect_from_env(StateHandle *handle);

/**
 * @brief Detaches the SharedState SHM segment and resets the handle (child process cleanup).
 * @param handle Pointer to StateHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int state_disconnect(StateHandle *handle);

/**
 * @brief Detaches and removes the SharedState SHM segment and SysV semaphore set (parent process cleanup).
 * @param handle Pointer to StateHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int state_destroy(StateHandle *handle);

/**
 * @brief Acquires the SharedState mutex (SEM_UNDO), automatically retrying on EINTR.
 * @param handle Pointer to an initialized StateHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int state_lock(StateHandle *handle);

/**
 * @brief Releases the SharedState mutex (SEM_UNDO).
 * @param handle Pointer to an initialized StateHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int state_unlock(StateHandle *handle);

/**
 * @brief Acquires one of the HALL_MAX_TRUCKS slots in the unloading hall and updates hall_trucks.
 *
 * Does not retry on EINTR so signals (e.g. signal 3) can interrupt a truck waiting outside the gate.
 *
 * @param handle Pointer to an initialized StateHandle.
 * @return 0 on success, or -1 on error/interruption (sets errno).
 */
int hall_enter(StateHandle *handle);

/**
 * @brief Updates hall_trucks and releases the unloading hall slot.
 * @param handle Pointer to an initialized StateHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int hall_leave(StateHandle *handle);

/**
 * @brief Acquires the single unloading bay at belt 1 and records unloading_truck_pid.
 *
 * Does not retry on EINTR so signals can interrupt a truck waiting inside the hall.
 *
 * @param handle Pointer to an initialized StateHandle.
 * @param truck_pid PID of the truck beginning to unload (must be > 0).
 * @return 0 on success, or -1 on error/interruption (sets errno).
 */
int hall_start_unload(StateHandle *handle, pid_t truck_pid);

/**
 * @brief Clears unloading_truck_pid and releases the unloading bay at belt 1.
 * @param handle Pointer to an initialized StateHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int hall_finish_unload(StateHandle *handle);
