#include "logger.h"
#include "config.h"
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include "ipc.h"
#include <stdlib.h>
#include "errors.h"

int main(){

    // mq init
    mq_struct mq_logger;
    mq_logger.fd = -1;
    mq_logger.name[0] = '\0';

    const char* name = getenv("LOGGER_MQ");
    if(name == NULL){
        fprintf(stderr, "No LOGGER_MQ env. Cannot open mq\n");
        exit(ERR_NOENV);
    }
    if(mq_connect(&mq_logger, name, O_RDONLY) == -1){
        return ERR_MSQCONNECT;
    }

    mq_disconnect(&mq_logger);
    return 0;
}

