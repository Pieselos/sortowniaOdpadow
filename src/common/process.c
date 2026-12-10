#include "process.h"
#include <stdio.h>
#include <unistd.h>

pid_t spawn_process(const char *path, char *const argv[]) {
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork error");
        return -1;
    }

    if (pid == 0) {
        execv(path, argv);
        perror("execv eror");
        _exit(127);
    } 

    return pid;
}

