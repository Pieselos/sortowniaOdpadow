#include "ipc.h"
#include "config.h"
#include "errors.h"
#include "logger.h"
#include <sys/ipc.h>   
#include <sys/sem.h>    
#include <fcntl.h>      
#include <sys/stat.h>   
#include <errno.h>      
#include <stdio.h>      
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/shm.h>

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
        log_pwarn("Cannot create message queue");
        mq->name[0] = '\0';
        return -1;
    }
    mq->fd = fd;
    return 0;
}

int mq_destroy(mq_struct *obj){
    if(obj == NULL){
        errno = EINVAL;
        return -1;
    }
    
    int status = 0;
    if (obj->fd != (mqd_t)-1){
        if (mq_close(obj->fd) == -1){
            log_pwarn("Cannot close message queue");
            status = -1;
        }
        obj->fd = (mqd_t)-1; 
    }
    if (obj->name[0] != '\0'){
        if (mq_unlink(obj->name) == -1 && errno != ENOENT){
            log_pwarn("Cannot unlink message queue");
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
            log_pwarn("Cannot receive message from mq");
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
            log_pwarn("Cannot send message to mq");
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
        log_pwarn("Cannot connect to message queue '%s'", name);
        return -1;
    }
    
    mq->fd = fd;
    snprintf(mq->name,MQ_NAME_LEN,"%s",name);
    return 0;
}

int mq_disconnect(mq_struct* mq){
    if(mq == NULL){
        errno = EINVAL;
        return -1;
    }
    int status = 0;
    if (mq->fd != (mqd_t) -1){
        if (mq_close(mq->fd) == -1){
            log_pwarn("Cannot close message queue");
            status = -1;
        }
        mq->fd = (mqd_t)-1;
    }
    mq->name[0] = '\0';
    return status;
}

int shm_create(shm_struct *shm, key_t key, size_t size){
    if(shm == NULL || size == 0 || key == (key_t)-1){
        errno = EINVAL;
        return -1;
    }
    shm->id = -1;
    shm->ptr = NULL;
    shm->size = 0;

    int flags = IPC_CREAT | 0600;
    if (key != IPC_PRIVATE){
        //If shm with that key exists errno  EEXIST  
        flags |= IPC_EXCL;
    }
    int shm_id = shmget(key,size,flags);
    if(shm_id == -1){
        log_pwarn("Cannot create shared memory");
        return -1;
    }

    void *ptr = shmat(shm_id,NULL,0);
    if(ptr == (void *)-1){
        int saved_errno = errno;
        log_pwarn("Cannot attach shared memory");
        shmctl(shm_id, IPC_RMID, NULL);
        errno = saved_errno;
        return -1;
    }

    memset(ptr,0,size);

    shm->id = shm_id;
    shm->size = size;
    shm->ptr =  ptr;
    return 0; 
}


int shm_connect_id(shm_struct *shm, int shm_id){
    if(shm == NULL || shm_id < 0){
        errno = EINVAL;
        return -1;
    }

    shm->id = -1;
    shm->ptr = NULL;
    shm->size = 0;
    
    struct shmid_ds ds;
    if(shmctl(shm_id, IPC_STAT, &ds) == -1){
        log_pwarn("Cannot read shm stats");
        return -1;
    }
    size_t size = ds.shm_segsz;

    void* ptr = shmat(shm_id, NULL, 0);
    if(ptr == (void*)-1){
        log_pwarn("Cannot attach shared memory");
        return -1;
    }
        
    shm->id = shm_id;
    shm->ptr = ptr;
    shm->size = size;
    return 0;
}


int shm_connect_key(shm_struct *shm, key_t key){
    if (shm == NULL || key == (key_t)-1 || key == IPC_PRIVATE){
        errno = EINVAL;
        return -1;
    }

    shm->id = -1;
    shm->ptr = NULL;
    shm->size = 0;

    int shm_id = -1;
    shm_id = shmget(key, 0, 0);
    if(shm_id == -1){
        log_pwarn("Cannot find shared memory id for key");
        return -1;
    }
    return shm_connect_id(shm, shm_id);
}

int shm_disconnect(shm_struct *shm){
    if(shm == NULL){
        errno = EINVAL;
        return -1;
    }
    int status = 0;
    if(shm->ptr != NULL && shm->ptr != (void*)-1){
        if (shmdt(shm->ptr) == -1){
            log_pwarn("Cannot detach shared memory");
            status = -1;
        }
        shm->ptr = NULL;
    }
    shm->id = -1;
    shm->size = 0;
    return status;
}

int shm_destroy(shm_struct *shm) {
    if (shm == NULL) {
        errno = EINVAL;
        return -1;
    }

    int shm_id = shm->id;
    int status = shm_disconnect(shm);
    if(shm_id >= 0){
        if(shmctl(shm_id,IPC_RMID,NULL) == -1 && errno != EINVAL && errno != EIDRM){
            log_pwarn("Cannot remove shared memory");
            status = -1;
        }
    }
    return status;

}
