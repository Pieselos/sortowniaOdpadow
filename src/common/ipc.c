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

mq_struct mq_create(void){
    mq_struct result;
    struct mq_attr attr;
    attr.mq_flags = 0;
    attr.mq_maxmsg = MAX_MSG_COUNT;
    attr.mq_msgsize = MAX_MSG_SIZE;
    attr.mq_curmsgs = 0;
    pid_t PID = getpid(); 
    snprintf(result.name,sizeof(result.name),"/sortownia_odpadow_%d",PID);
    mqd_t mq = mq_open(result.name, O_CREAT | O_RDONLY, 0600, &attr);
    if (mq == (mqd_t)-1){
        perror("Cannot create message queue");
        exit(ERR_MSQCREATE);
    }
    result.fd = mq;
    return(result);

}

int mq_destroy(mq_struct *obj){
    if(obj == NULL){
        return -1;
    }
    
    int status = 0;
    if (obj->fd != (mqd_t)-1){
        if (mq_close(obj->fd) == -1){
            perror("Cannot close message queue");
            status = -1;
        }
        obj->fd = (mqd_t)-1; 
    }
    if (obj->name[0] != '\0'){
        if (mq_unlink(obj->name) == -1 && errno != ENOENT){
            perror("Cannot unlink message queue");
            status = -1;
        }
        obj->name[0] = '\0';
    }
    return status;

}