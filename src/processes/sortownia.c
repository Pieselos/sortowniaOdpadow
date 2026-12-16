#include "sortownia.h"
#include "errors.h"
#include "config.h"
#include "ipc.h"
#include "process.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

int main(){
    mq_struct logger_mq;
    if(mq_create(&logger_mq) == -1){
        exit(ERR_MSQCREATE);
    }
    printf("Storzono kolejke\n");
    if(setenv("LOGGER_MQ", logger_mq.name, 1) == -1){
            perror("Cannot change env value");
            mq_destroy(&logger_mq);
            exit(ERR_ENV_CHANGE);
    }
    char *logger_args[] = {"logger",NULL};
    pid_t pid_logger = spawn_process("./logger", logger_args);

    if(pid_logger == (pid_t)-1){
        mq_destroy(&logger_mq);
        exit(ERR_LOGGER_EXEC);
    }

    waitpid(pid_logger, NULL, 0);
    mq_destroy(&logger_mq);
    printf("Usunieto kolejke\n");
    return 0;    
} 