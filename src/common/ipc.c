#include "ipc.h"
#include "config.h"
#include "errors.h"
#include <sys/ipc.h>   
#include <sys/sem.h>    
#include <fcntl.h>      
#include <sys/stat.h>   
#include <errno.h>      
#include <stdio.h>      
#include <stdlib.h>
#include <unistd.h>


void mq_create(void){
    struct mq_attr attr;
    attr.mq_flags = 0;
    attr.mq_maxmsg = MAX_MSG_COUNT;
    attr.mq_msgsize = MAX_MSG_SIZE;
    attr.mq_curmsgs = 0;
    char mq_name[128];
    pid_t PID = getpid(); 
    snprintf(mq_name,sizeof(mq_name),"/sortownia_odpadow_%d",PID);
    mqd_t mq = mq_open(mq_name, O_CREAT | O_RDONLY, 0600, &attr);
    if (mq == (mqd_t)-1){
        perror("Cannot create message queue");
        exit(ERR_MSQCREATE);
    }
    if(setenv("LOGGER_MQ", mq_name, 1) == -1){
        perror("Cannot change env value");
        exit(ERR_ENV_CHANGE);
    }


}