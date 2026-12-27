#pragma once

typedef enum LogRole {
    ROLE_SORTOWNIA = 0,
    ROLE_LOGGER,
    ROLE_DYSPOZYTOR,
    ROLE_KASA,
    ROLE_PRACOWNIK,
    ROLE_PRACOWNIK_P4,
    ROLE_SMIECIARKA,
    ROLE_COUNT
} LogRole;

/**
 * @brief Sets the role used for all subsequent log calls in this process.
 * @note Call once at the start of main() in every process.
 */
void log_set_role(LogRole role);

/**
 * @brief Returns the currently configured role of this process (or ROLE_COUNT if unset).
 */
LogRole log_get_role(void);

/**
 * @brief Opens the logger message queue for non-blocking writes (O_WRONLY | O_NONBLOCK).
 * @param mq_name Queue name starting with '/' (e.g. from getenv("LOGGER_MQ")).
 * @return 0 on success, or -1 on error (sets errno).
 */
int log_client_init(const char *mq_name);

/**
 * @brief Closes the logger client queue descriptor without unlinking it.
 */
void log_client_close(void);

/**
 * @brief Prints a colored diagnostic line to stdout and sends a plain-text copy to the logger queue.
 * @param fmt printf-style format string.
 * @return 0 if sent to the logger queue, or -1 if queue is unavailable/full (stdout is still written).
 */
int log_event(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));

/**
 * @brief Prints a colored diagnostic line only to stdout (does not send to the logger queue).
 * @param fmt printf-style format string.
 */
void log_stdout(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));

/**
 * @brief Prints a colored NOTICE message to stderr (preserves errno).
 * @param fmt printf-style format string.
 */
void log_notice(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));

/**
 * @brief Prints a colored WARN message to stderr (preserves errno).
 * @param fmt printf-style format string.
 */
void log_warn(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));

/**
 * @brief Prints a colored WARN message to stderr with ": <strerror(errno)>" appended (preserves errno).
 * @param fmt printf-style format string.
 */
void log_pwarn(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));

/**
 * @brief Prints a colored FATAL error message to stderr (does not call exit(); preserves errno).
 * @param fmt printf-style format string.
 */
void log_fatal(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));

/**
 * @brief Prints a colored FATAL message to stderr with ": <strerror(errno)>" appended (does not call exit(); preserves errno).
 * @param fmt printf-style format string.
 */
void log_pfatal(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));
