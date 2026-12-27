#include "logger.h"
#include "config.h"
#include "ipc.h"
#include "sim_time.h"

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define ANSI_RESET        "\033[0m"
#define ANSI_LEVEL_NOTICE "\033[1;96m"    /* bold bright cyan */
#define ANSI_LEVEL_WARN   "\033[1;93m"    /* bold bright yellow */
#define ANSI_LEVEL_FATAL  "\033[1;97;41m" /* bold bright white on red background */

typedef struct RoleStyle {
    const char *label;
    const char *color;
} RoleStyle;

static const RoleStyle ROLE_STYLES[ROLE_COUNT] = {
    [ROLE_SORTOWNIA]    = { "SORTOWNIA",    "\033[1;36m" }, /* bold cyan */
    [ROLE_LOGGER]       = { "LOGGER",       "\033[90m"   }, /* bright black / gray */
    [ROLE_DYSPOZYTOR]   = { "DYSPOZYTOR",   "\033[1;31m" }, /* bold red */
    [ROLE_KASA]         = { "KASA",         "\033[1;33m" }, /* bold yellow */
    [ROLE_PRACOWNIK]    = { "PRACOWNIK",    "\033[1;32m" }, /* bold green */
    [ROLE_PRACOWNIK_P4] = { "PRACOWNIK_P4", "\033[1;35m" }, /* bold magenta */
    [ROLE_SMIECIARKA]   = { "SMIECIARKA",   "\033[1;34m" }  /* bold blue */
};

static LogRole g_process_role = ROLE_COUNT;
static mq_struct g_log_mq = { .fd = (mqd_t)-1, .name = "" };

void log_set_role(LogRole role) {
    g_process_role = role;
}

LogRole log_get_role(void) {
    return g_process_role;
}

static const RoleStyle *get_role_style(LogRole role) {
    static const RoleStyle fallback = { "UNKNOWN", ANSI_RESET };
    if (role < 0 || role >= ROLE_COUNT) {
        return &fallback;
    }
    return &ROLE_STYLES[role];
}

static void format_timestamp(char *buf, size_t size) {
    sim_format_time(buf, size);
}

static void format_and_print_stdout(
    char *plain_buf,
    size_t plain_size,
    const char *fmt,
    va_list args
) {
    const RoleStyle *style = get_role_style(g_process_role);

    char time_buf[32];
    format_timestamp(time_buf, sizeof(time_buf));

    char msg_buf[MAX_MSG_SIZE - 64];
    vsnprintf(msg_buf, sizeof(msg_buf), fmt, args);

    pid_t pid = getpid();

    if (plain_buf != NULL && plain_size > 0) {
        snprintf(plain_buf, plain_size, "%s [%s pid=%d] - %s", time_buf, style->label, (int)pid, msg_buf);
    }

    char out_buf[MAX_MSG_SIZE + 96];
    int out_len;
    if (isatty(STDOUT_FILENO)) {
        out_len = snprintf(
            out_buf,
            sizeof(out_buf),
            "%s %s[%s pid=%d]%s - %s\n",
            time_buf,
            style->color,
            style->label,
            (int)pid,
            ANSI_RESET,
            msg_buf
        );
    } else {
        // No color if stdout isn't terminal
        out_len = snprintf(
            out_buf,
            sizeof(out_buf),
            "%s [%s pid=%d] - %s\n",
            time_buf,
            style->label,
            (int)pid,
            msg_buf
        );
    }

    if (out_len > 0) {
        size_t to_write = (size_t)out_len < sizeof(out_buf) ? (size_t)out_len : sizeof(out_buf) - 1;
        ssize_t ignored = write(STDOUT_FILENO, out_buf, to_write);
        (void)ignored;
    }
}

static void format_and_print_stderr(
    const char *level_label,
    const char *level_color,
    int append_errno,
    const char *fmt,
    va_list args
) {
    int saved_errno = errno;
    const RoleStyle *style = get_role_style(g_process_role);

    char time_buf[32];
    format_timestamp(time_buf, sizeof(time_buf));

    char msg_buf[MAX_MSG_SIZE - 64];
    vsnprintf(msg_buf, sizeof(msg_buf), fmt, args);

    const char *err_sep = append_errno ? ": " : "";
    const char *err_str = append_errno ? strerror(saved_errno) : "";

    pid_t pid = getpid();

    char out_buf[MAX_MSG_SIZE + 192];
    int out_len;
    if (isatty(STDERR_FILENO)) {
        out_len = snprintf(
            out_buf,
            sizeof(out_buf),
            "%s %s[%s]%s %s[%s pid=%d]%s - %s%s%s\n",
            time_buf,
            level_color,
            level_label,
            ANSI_RESET,
            style->color,
            style->label,
            (int)pid,
            ANSI_RESET,
            msg_buf,
            err_sep,
            err_str
        );
    } else {
        out_len = snprintf(
            out_buf,
            sizeof(out_buf),
            "%s [%s] [%s pid=%d] - %s%s%s\n",
            time_buf,
            level_label,
            style->label,
            (int)pid,
            msg_buf,
            err_sep,
            err_str
        );
    }

    if (out_len > 0) {
        size_t to_write = (size_t)out_len < sizeof(out_buf) ? (size_t)out_len : sizeof(out_buf) - 1;
        ssize_t ignored = write(STDERR_FILENO, out_buf, to_write);
        (void)ignored;
    }

    errno = saved_errno;
}

int log_client_init(const char *mq_name) {
    return mq_connect(&g_log_mq, mq_name, O_WRONLY | O_NONBLOCK);
}

void log_client_close(void) {
    mq_disconnect(&g_log_mq);
}

int log_event(const char *fmt, ...) {
    char plain_buf[MAX_MSG_SIZE];

    va_list args;
    va_start(args, fmt);
    format_and_print_stdout(plain_buf, sizeof(plain_buf), fmt, args);
    va_end(args);

    if (g_log_mq.fd == (mqd_t)-1) {
        errno = EBADF;
        return -1;
    }

    return mq_write(&g_log_mq, plain_buf);
}

void log_stdout(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    format_and_print_stdout(NULL, 0, fmt, args);
    va_end(args);
}

void log_notice(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    format_and_print_stderr("NOTICE", ANSI_LEVEL_NOTICE, 0, fmt, args);
    va_end(args);
}

void log_warn(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    format_and_print_stderr("WARN", ANSI_LEVEL_WARN, 0, fmt, args);
    va_end(args);
}

void log_pwarn(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    format_and_print_stderr("WARN", ANSI_LEVEL_WARN, 1, fmt, args);
    va_end(args);
}

void log_fatal(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    format_and_print_stderr("FATAL", ANSI_LEVEL_FATAL, 0, fmt, args);
    va_end(args);
}

void log_pfatal(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    format_and_print_stderr("FATAL", ANSI_LEVEL_FATAL, 1, fmt, args);
    va_end(args);
}
