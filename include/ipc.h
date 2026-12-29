#pragma once
#include <sys/types.h>  
#include <mqueue.h>   
#include "config.h"  
#include <sys/sem.h>

// Message queue

typedef struct mq_struct {
    mqd_t fd;
    char name[MQ_NAME_LEN];
} mq_struct;


// MQ declarations

/**
 * @brief Creates a new POSIX message queue named "<prefix>_<PID>" (O_CREAT | O_EXCL | O_RDONLY, 0600).
 * @param mq Output pointer to mq_struct to initialize.
 * @param prefix Queue name prefix starting with '/' (e.g. "/sortownia_logger" or "/sortownia_kasa").
 * @param msg_size Maximum size of a single message in bytes (> 0).
 * @param max_msgs Maximum number of queued messages (> 0).
 * @return 0 on success, or -1 on error (sets errno).
 */
int mq_create(mq_struct *mq, const char *prefix, long msg_size, long max_msgs);

/**
 * @brief Closes and unlinks a POSIX message queue (parent process cleanup).
 * @param obj Pointer to mq_struct.
 * @return 0 on success, -1 on error.
 */
int mq_destroy(mq_struct *obj);

/**
 * @brief Reads a single message from the queue and null-terminates the buffer.
 * @param mq Pointer to an open mq_struct.
 * @param buffer Destination buffer (must be at least MAX_MSG_SIZE bytes).
 * @param buff_size Size of destination buffer in bytes.
 * @return Number of bytes received (>= 0) on success, or -1 on error (sets errno).
 */
ssize_t mq_read(const mq_struct *mq, char *buffer, size_t buff_size);

/**
 * @brief Sends a null-terminated string to the queue with default FIFO priority (0).
 * @param mq Pointer to an open mq_struct.
 * @param buffer Null-terminated string to send (strlen(buffer) + 1 <= MAX_MSG_SIZE).
 * @return 0 on success, or -1 on error (sets errno).
 */
int mq_write(const mq_struct *mq, const char *buffer);

/**
 * @brief Sends a null-terminated string to the queue with a specified priority.
 * @param mq Pointer to an open mq_struct.
 * @param buffer Null-terminated string to send (strlen(buffer) + 1 <= MAX_MSG_SIZE).
 * @param priority Message priority (0 = lowest; higher values are delivered first).
 * @return 0 on success, or -1 on error (sets errno).
 */
int mq_write_prio(const mq_struct *mq, const char *buffer, unsigned int priority);

/**
 * @brief Sends a fixed-size binary payload to the queue with default FIFO priority (0).
 * @param mq Pointer to an open mq_struct.
 * @param data Pointer to the binary data to send.
 * @param size Number of bytes to send (> 0).
 * @return 0 on success, or -1 on error (sets errno).
 */
int mq_write_binary(const mq_struct *mq, const void *data, size_t size);

/**
 * @brief Sends a fixed-size binary payload to the queue with a specified priority.
 * @param mq Pointer to an open mq_struct.
 * @param data Pointer to the binary data to send.
 * @param size Number of bytes to send (> 0).
 * @param priority Message priority (0 = lowest; higher values are delivered first).
 * @return 0 on success, or -1 on error (sets errno).
 */
int mq_write_binary_prio(const mq_struct *mq, const void *data, size_t size, unsigned int priority);

/**
 * @brief Receives a binary message from the queue without adding a null terminator.
 * @param mq Pointer to an open mq_struct.
 * @param buffer Destination buffer (must be at least the queue's mq_msgsize bytes).
 * @param buff_size Size of destination buffer in bytes (> 0).
 * @return Number of bytes received (>= 0) on success, or -1 on error (sets errno).
 */
ssize_t mq_read_binary(const mq_struct *mq, void *buffer, size_t buff_size);

/**
 * @brief Opens an existing POSIX message queue by name (child processes).
 * @param mq Output pointer to mq_struct to initialize.
 * @param name Queue name starting with '/' (e.g. from getenv("LOGGER_MQ")).
 * @param flags Open flags (e.g. O_RDONLY or O_WRONLY | O_NONBLOCK).
 * @return 0 on success, or -1 on error (sets errno).
 */
int mq_connect(mq_struct *mq, const char *name, int flags);

/**
 * @brief Closes the queue descriptor without unlinking the queue (child process cleanup).
 * @param mq Pointer to mq_struct.
 * @return 0 on success, or -1 on error.
 */
int mq_disconnect(mq_struct *mq); 

// Shared memory (System V)

typedef struct shm_struct {
    int id;
    void *ptr;
    size_t size;
} shm_struct;

// SHM declarations

/**
 * @brief Creates and attaches a new System V shared memory segment (parent process).
 * @param shm Output pointer to shm_struct to initialize.
 * @param key IPC_PRIVATE or a key from ftok() (IPC_EXCL is added when key != IPC_PRIVATE).
 * @param size Segment size in bytes (must be > 0).
 * @return 0 on success, or -1 on error (sets errno).
 */
int shm_create(shm_struct *shm, key_t key, size_t size);

/**
 * @brief Attaches to an existing shared memory segment by its shmid (child processes).
 * @param shm Output pointer to shm_struct to initialize.
 * @param shm_id Valid shared memory ID (e.g. from getenv()).
 * @return 0 on success, or -1 on error (sets errno).
 */
int shm_connect_id(shm_struct *shm, int shm_id);

/**
 * @brief Looks up and attaches to an existing shared memory segment by key (child processes).
 * @param shm Output pointer to shm_struct to initialize.
 * @param key Key from ftok() matching the existing segment.
 * @return 0 on success, or -1 on error (sets errno).
 */
int shm_connect_key(shm_struct *shm, key_t key);

/**
 * @brief Detaches the shared memory segment from the current process without removing it (child cleanup).
 * @param shm Pointer to shm_struct.
 * @return 0 on success, or -1 on error.(sets errno)
 */
int shm_disconnect(shm_struct *shm);

/**
 * @brief Detaches and marks the shared memory segment for removal via IPC_RMID (parent cleanup).
 * @param shm Pointer to shm_struct.
 * @return 0 on success, or -1 on error.(sets errno)
 */
int shm_destroy(shm_struct *shm);

// Semaphores (System V)

typedef struct sem_struct {
    int id;
    int count;
} sem_struct;

// SEM declarations

/**
 * @brief Creates a new System V semaphore set (parent process).
 * @param sem Output pointer to sem_struct to initialize.
 * @param key IPC_PRIVATE or a key from ftok() (IPC_EXCL is added when key != IPC_PRIVATE).
 * @param count Number of semaphores in the set (must be > 0).
 * @return 0 on success, or -1 on error (sets errno).
 */
int sem_create(sem_struct *sem, key_t key, int count);

/**
 * @brief Connects to an existing System V semaphore set by its semid and reads its size via IPC_STAT (child processes).
 * @param sem Output pointer to sem_struct to initialize.
 * @param sem_id Valid semaphore set ID (e.g. from getenv()).
 * @return 0 on success, or -1 on error (sets errno).
 */
int sem_connect_id(sem_struct *sem, int sem_id);

/**
 * @brief Looks up an existing System V semaphore set by key and reads its size via IPC_STAT (child processes).
 * @param sem Output pointer to sem_struct to initialize.
 * @param key Key from ftok() matching the existing set (cannot be IPC_PRIVATE).
 * @return 0 on success, or -1 on error (sets errno).
 */
int sem_connect_key(sem_struct *sem, key_t key);

/**
 * @brief Performs a single semop() operation with arbitrary delta and flags.
 * @param sem Pointer to an initialized sem_struct.
 * @param sem_num Semaphore index within the set (0 .. sem->count - 1).
 * @param delta Operation delta (< 0 waits/decrements, > 0 increments, 0 waits for zero).
 * @param flags semop() flags (e.g. 0, IPC_NOWAIT, SEM_UNDO).
 * @return 0 on success, or -1 on error/EINTR/EAGAIN (sets errno).
 */
int sem_op(const sem_struct *sem, int sem_num, short delta, short flags);

/**
 * @brief Performs a P (decrement by 1) operation via sem_op().
 * @param sem Pointer to an initialized sem_struct.
 * @param sem_num Semaphore index within the set (0 .. sem->count - 1).
 * @param flags semop() flags (e.g. 0, IPC_NOWAIT, SEM_UNDO).
 * @return 0 on success, or -1 on error/EINTR/EAGAIN (sets errno).
 */
int sem_down(const sem_struct *sem, int sem_num, short flags);

/**
 * @brief Performs a V (increment by 1) operation via sem_op().
 * @param sem Pointer to an initialized sem_struct.
 * @param sem_num Semaphore index within the set (0 .. sem->count - 1).
 * @param flags semop() flags (e.g. 0, IPC_NOWAIT, SEM_UNDO).
 * @return 0 on success, or -1 on error/EINTR/EAGAIN (sets errno).
 */
int sem_up(const sem_struct *sem, int sem_num, short flags);

/**
 * @brief Sets the value of a single semaphore via semctl(SETVAL).
 * @param sem Pointer to an initialized sem_struct.
 * @param sem_num Semaphore index within the set (0 .. sem->count - 1).
 * @param val Non-negative value to assign (must be >= 0).
 * @return 0 on success, or -1 on error (sets errno).
 */
int sem_setval(const sem_struct *sem, int sem_num, int val);

/**
 * @brief Removes the semaphore set via IPC_RMID and resets sem (parent cleanup, idempotent when id < 0).
 * @param sem Pointer to sem_struct.
 * @return 0 on success, or -1 on error (sets errno).
 */
int sem_destroy(sem_struct *sem);
