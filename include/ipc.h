#pragma once
#include <sys/types.h>  
#include <mqueue.h>   
#include "config.h"  

// Message queue

typedef struct {
    mqd_t fd;
    char name[MQ_NAME_LEN];
} mq_struct;


// MQ declarations

/**
 * @brief Creates a new POSIX message queue named "/sortownia_odpadow_<PID>" (O_CREAT | O_RDONLY).
 * @param mq Output pointer to mq_struct to initialize.
 * @return 0 on success, or -1 on error (sets errno).
 */
int mq_create(mq_struct *mq);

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