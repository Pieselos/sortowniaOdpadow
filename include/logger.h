#pragma once

typedef enum {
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
 * @param role Sender role (determines label and ANSI color).
 * @param fmt printf-style format string.
 * @return 0 if sent to the logger queue, or -1 if queue is unavailable/full (stdout is still written).
 */
int log_event(LogRole role, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

/**
 * @brief Prints a colored diagnostic line only to stdout (does not send to the logger queue).
 * @param role Sender role (determines label and ANSI color).
 * @param fmt printf-style format string.
 */
void log_stdout(LogRole role, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
