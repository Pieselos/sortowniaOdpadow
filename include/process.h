#pragma once
#include <sys/types.h>

/**
 * @brief Spawns a new child process via fork() and execv().
 * @param path Path to the executable file.
 * @param argv NULL-terminated argument vector.
 * @return Child PID on success, or -1 on fork() error (child exits with code 127 if execv() fails).
 */
pid_t spawn_process(const char *path, char *const argv[]);

