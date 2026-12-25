#include "process.h"
#include "logger.h"

#include <unistd.h>

pid_t spawn_process(const char *path, char *const argv[]) {
    pid_t pid = fork();
    if (pid == -1) {
        log_pwarn("fork failed");
        return -1;
    }

    if (pid == 0) {
        execv(path, argv);
        log_pfatal("execv('%s') failed", path);
        _exit(127);
    }

    return pid;
}
