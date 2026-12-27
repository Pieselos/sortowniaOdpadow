#pragma once
#include "ipc.h"
#include <stdbool.h>
#include "types.h"

/**
 * @brief Circular buffer (ring buffer) stored in System V shared memory (SHM).
 *
 * Both belts (belt 1 and belt 2) use the same limits: max_vol = K, max_mass = M_belt
 * (0 in max_vol/max_mass optionally disables the corresponding limit).
 */
typedef struct BeltBuffer {
    int capacity;          /* number of slots in items[] */
    int head;              /* read index (consumer) */
    int tail;              /* write index (producer) */
    int count;             /* current number of items on the belt */
    int curr_vol;          /* current total volume on the belt */
    int curr_mass;         /* current total mass on the belt */
    int max_vol;           /* volume limit K (0 = unlimited) */
    int max_mass;          /* mass limit M_belt (0 = unlimited) */
    int waiting_producers; /* number of producers waiting for space/K/M */
    bool closed;           /* true after signal 3 (no more deliveries) */
    WasteItem items[];     /* flexible array member allocated via shmget() */
} BeltBuffer;

/**
 * @brief Process-local handle to a belt (SHM + System V semaphore set).
 */
typedef struct BeltHandle
{
    shm_struct shm;
    sem_struct sem;
    BeltBuffer *buf;
} BeltHandle;


/**
 * @brief Resets BeltHandle fields to safe uninitialized values (-1, NULL, 0).
 */
void belt_handle_reset(BeltHandle *belt);

/**
 * @brief Creates the SHM segment (with flexible array) and SysV semaphore set for a belt (parent process).
 * @param belt Output pointer to BeltHandle to initialize.
 * @param key IPC key (e.g. IPC_PRIVATE or result of ftok()).
 * @param capacity Number of slots in the ring buffer (> 0).
 * @param max_vol Volume limit K (0 = unlimited).
 * @param max_mass Mass limit M_belt (0 = unlimited).
 * @return 0 on success, or -1 on error (sets errno and cleans up partially created resources).
 */
int belt_create(BeltHandle *belt, key_t key, int capacity, int max_vol, int max_mass);

/**
 * @brief Connects a child process to an existing belt by its SHM and semaphore IDs.
 * @param belt Output pointer to BeltHandle to initialize.
 * @param shm_id Existing SHM segment ID.
 * @param sem_id Existing SysV semaphore set ID.
 * @return 0 on success, or -1 on error (sets errno).
 */
int belt_connect(BeltHandle *belt, int shm_id, int sem_id);

/**
 * @brief Detaches the belt SHM segment and resets the handle (child process cleanup).
 * @param belt Pointer to BeltHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int belt_disconnect(BeltHandle *belt);

/**
 * @brief Detaches and removes the belt SHM segment and SysV semaphore set (parent process cleanup).
 * @param belt Pointer to BeltHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int belt_destroy(BeltHandle *belt);

/**
 * @brief Pushes a waste item onto the belt, blocking if capacity, volume, or mass limits are reached.
 * @param belt Pointer to an initialized BeltHandle.
 * @param item Waste item to place on the belt (type must be valid and driver_id >= 0).
 * @return 0 on success, or -1 on error (sets errno: EINVAL for invalid arguments/oversized item,
 *         EPIPE if the belt is closed, EINTR if interrupted by a signal while waiting).
 */
int belt_push(BeltHandle *belt, WasteItem item);

/**
 * @brief Pops the oldest waste item from the belt, blocking until an item is available or the belt is closed.
 * @param belt Pointer to an initialized BeltHandle.
 * @param out Output pointer where the popped WasteItem will be stored.
 * @return 1 if an item was popped, 0 if the belt is closed and empty (EOF),
 *         or -1 on error (sets errno, e.g. EINVAL or EINTR if interrupted by a signal).
 */
int belt_pop(BeltHandle *belt, WasteItem *out);

/**
 * @brief Marks the belt as closed and wakes all waiting consumers and producers.
 *
 * Consumers will continue draining remaining items until the belt is empty, then receive 0 from belt_pop().
 * Any producers waiting for space will wake up and receive -1 with errno == EPIPE.
 * Safe to call multiple times (idempotent).
 *
 * @param belt Pointer to an initialized BeltHandle.
 * @param consumer_count Number of consumer processes to wake via BELT_SEM_ITEMS (>= 0; e.g. 3 for belt 1, 1 for belt 2).
 * @return 0 on success, or -1 on error (sets errno).
 */
int belt_close(BeltHandle *belt, int consumer_count);



/**
 * @brief Pushes a waste item onto the belt, blocking until capacity, volume, and mass limits allow it.
 *
 * Fails immediately with EINVAL if the handle/item is invalid or if the item exceeds the belt's
 * configured limits on an empty belt. Returns -1 with errno = EPIPE if the belt has been closed,
 * or -1 with errno = EINTR if interrupted by a signal while waiting.
 *
 * @param belt Pointer to an initialized BeltHandle.
 * @param item WasteItem to place on the belt.
 * @return 0 on success, or -1 on error (sets errno).
 */
int belt_push(BeltHandle *belt, WasteItem item);

int belt_pop(BeltHandle *belt, WasteItem *out);