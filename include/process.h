#pragma once
#include <sys/types.h>

pid_t spawn_process(const char *path, char *const argv[]);
