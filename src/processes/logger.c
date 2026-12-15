#include "logger.h"
#include "config.h"
#include <stdio.h>
#include <unistd.h>
#include "ipc.h"
#include <stdlib.h>

int main(){
    mq_struct mq_logger;
    snprintf(mq_logger.name, sizeof(mq_logger.name), "%s",getenv("LOGGER_MQ"));
    printf("%s\n", mq_logger.name);  
    sleep(5);
    return 0;
}

