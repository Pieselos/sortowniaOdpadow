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
#include <string.h>

int mq_create(mq_struct *mq){
    if (mq == NULL){
        errno = EINVAL;
        return -1;
    }

    mq->fd = (mqd_t)-1;
    mq->name[0] = '\0';

    struct mq_attr attr;
    attr.mq_flags = 0;
    attr.mq_maxmsg = MAX_MSG_COUNT;
    attr.mq_msgsize = MAX_MSG_SIZE;
    attr.mq_curmsgs = 0;

    pid_t PID = getpid(); 
    snprintf(mq->name, sizeof(mq->name), "/sortownia_odpadow_%d", PID);
    mqd_t fd = mq_open(mq->name, O_CREAT | O_RDONLY, 0600, &attr);
    if (fd == (mqd_t)-1){
        perror("Cannot create message queue");
        mq->name[0] = '\0';
        return -1;
    }
    mq->fd = fd;
    return 0;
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

ssize_t mq_read(const mq_struct *mq, char *buffer, size_t buff_size){
    if (mq == NULL || mq->fd == (mqd_t)-1 || buffer == NULL || buff_size < MAX_MSG_SIZE ){
        errno = EINVAL;
        return -1;
    }
    ssize_t msg_len = mq_receive(mq->fd, buffer, buff_size, NULL);
    if(msg_len == -1){
        if (errno != EINTR && errno != EAGAIN){
            perror("Cannot receive message from mq");
        }
        return -1;
    }
    if ((size_t)msg_len < buff_size){
        buffer[msg_len] = '\0';
    }else{
        buffer[buff_size - 1] = '\0';
    }
    return msg_len;
}

int mq_write(const mq_struct *mq,const char *buffer){    
    return mq_write_prio(mq,buffer,0);
}

int mq_write_prio(const mq_struct *mq, const char *buffer, unsigned int priority){    
    if (mq == NULL || mq->fd == (mqd_t)-1 || buffer == NULL){
        errno = EINVAL;
        return -1;
    }
    
    size_t msg_len = strlen(buffer) + 1;
    if (msg_len > MAX_MSG_SIZE){
        errno = EMSGSIZE;
        return -1;
    }
    if (mq_send(mq->fd, buffer, msg_len, priority) == -1){
        if(errno != EINTR && errno != EAGAIN){
            perror("Cannot send message to mq");
        }
        return -1;
    }

    return 0;

}

int mq_connect(mq_struct *mq, const char *name, int flags){
    if(name == NULL || mq == NULL || name[0] != '/'){
        errno = EINVAL;
        return -1;
    }
    mq->fd = (mqd_t)-1;
    mq->name[0] = '\0';

    if (strlen(name) >= sizeof(mq->name)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    mqd_t fd = mq_open(name, flags);
    if(fd == (mqd_t)-1){
        perror("Cannot connect to message queue");
        return -1;
    }
    
    mq->fd = fd;
    snprintf(mq->name,MQ_NAME_LEN,"%s",name);
    return 0;
}

int mq_disconnect(mq_struct* mq){
    if(mq == NULL){
        return -1;
    }
    int status = 0;
    if (mq->fd != (mqd_t) -1){
        if (mq_close(mq->fd) == -1){
            perror("Cannot close message queue");
            status = -1;
        }
        mq->fd = (mqd_t)-1;
    }
    mq->name[0] = '\0';
    return status;
}


