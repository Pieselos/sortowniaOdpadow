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

int mq_create(mq_struct *mq, const char *prefix, long msg_size, long max_msgs){
    if (mq == NULL || prefix == NULL || prefix[0] != '/' || msg_size <= 0 || max_msgs <= 0){
        errno = EINVAL;
        return -1;
    }

    mq->fd = (mqd_t)-1;
    mq->name[0] = '\0';

    struct mq_attr attr;
    attr.mq_flags = 0;
    attr.mq_maxmsg = max_msgs;
    attr.mq_msgsize = msg_size;
    attr.mq_curmsgs = 0;

    pid_t pid = getpid();
    int written = snprintf(mq->name, sizeof(mq->name), "%s_%d", prefix, (int)pid);
    if (written < 0 || (size_t)written >= sizeof(mq->name)){
        mq->name[0] = '\0';
        errno = ENAMETOOLONG;
        return -1;
    }

    mqd_t fd = mq_open(mq->name, O_CREAT | O_EXCL | O_RDONLY, 0600, &attr);
    if (fd == (mqd_t)-1){
        log_pwarn("Cannot create message queue '%s'", mq->name);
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
            log_pwarn("Cannot close message queue '%s' (fd=%d)", obj->name, (int)obj->fd);
            status = -1;
        }
        obj->fd = (mqd_t)-1; 
    }
    if (obj->name[0] != '\0'){
        if (mq_unlink(obj->name) == -1 && errno != ENOENT){
            log_pwarn("Cannot unlink message queue '%s'", obj->name);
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
            log_pwarn("Cannot receive message from mq '%s' (fd=%d)", mq->name, (int)mq->fd);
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
            log_pwarn("Cannot send message to mq '%s' (fd=%d)", mq->name, (int)mq->fd);
        }
        return -1;
    }

    return 0;

}

int mq_write_binary_prio(const mq_struct *mq, const void *data, size_t size, unsigned int priority){
    if(mq == NULL || data == NULL || size == 0 || mq->fd == (mqd_t)-1){
        errno = EINVAL;
        return -1;
    }
    if(mq_send(mq->fd, (const char*)data, size, priority) == -1){
        if(errno != EINTR && errno != EAGAIN){
            log_pwarn("Cannot send message to mq '%s' (fd=%d)", mq->name, (int)mq->fd);
        }
        return -1;
    }

    return 0;
}

int mq_write_binary(const mq_struct *mq, const void *data, size_t size){
    return mq_write_binary_prio(mq,data,size,0);
}

ssize_t mq_read_binary(const mq_struct *mq, void *buffer, size_t buff_size){
    if(mq == NULL || mq->fd == (mqd_t)-1 || buffer == NULL || buff_size == 0){
        errno = EINVAL;
        return -1;
    }
    ssize_t msg_len = mq_receive(mq->fd, buffer, buff_size, NULL);
    if(msg_len == -1){
        if (errno != EINTR && errno != EAGAIN){
            log_pwarn("Cannot receive message from mq '%s' (fd=%d)", mq->name, (int)mq->fd);
        }
        return -1;
    }
    return msg_len;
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
            log_pwarn("Cannot close message queue '%s' (fd=%d)", mq->name, (int)mq->fd);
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
        log_pwarn("Cannot create shared memory (key=%ld, size=%zu)", (long)key, size);
        return -1;
    }

    void *ptr = shmat(shm_id,NULL,0);
    if(ptr == (void *)-1){
        int saved_errno = errno;
        log_pwarn("Cannot attach shared memory (id=%d)", shm_id);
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
        log_pwarn("Cannot read shm stats (id=%d)", shm_id);
        return -1;
    }
    size_t size = ds.shm_segsz;

    void* ptr = shmat(shm_id, NULL, 0);
    if(ptr == (void*)-1){
        log_pwarn("Cannot attach shared memory (id=%d)", shm_id);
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
        log_pwarn("Cannot find shared memory id (key=%ld)", (long)key);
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
            log_pwarn("Cannot detach shared memory (id=%d)", shm->id);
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
            log_pwarn("Cannot remove shared memory (id=%d)", shm_id);
            status = -1;
        }
    }
    return status;

}
//Manual recommends using union
union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

int sem_create(sem_struct *sem, key_t key, int count) {
    if (sem == NULL || key == (key_t)-1 || count <= 0) {
        errno = EINVAL;
        return -1;
    }

    sem->id = -1;
    sem->count = 0;

    int flags = IPC_CREAT | 0600;
    if (key != IPC_PRIVATE) {
        flags |= IPC_EXCL;
    }

    int sem_id = semget(key, count, flags);
    if (sem_id == -1) {
        log_pwarn("Cannot create semaphore set (key=%ld, count=%d)", (long)key, count);
        return -1;
    }

    sem->id = sem_id;
    sem->count = count;
    return 0;
}

int sem_connect_id(sem_struct *sem, int sem_id){
    if(sem == NULL || sem_id < 0){
        errno = EINVAL;
        return -1;
    }

    sem->count = 0;
    sem->id = -1;

    struct semid_ds ds;
    union semun arg;
    arg.buf = &ds;
    
    if(semctl(sem_id, 0, IPC_STAT, arg) == -1){
        log_pwarn("Cannot read sem stats (id=%d)", sem_id);
        return -1;
    }

    sem->id = sem_id;
    sem->count = (int)ds.sem_nsems;
    return 0;
}

int sem_connect_key(sem_struct *sem, key_t key){
        
    if(sem == NULL || key == (key_t)-1 || key == IPC_PRIVATE){
        errno = EINVAL;
        return -1;
    }
    
    sem->count = 0;
    sem->id = -1;

    int sem_id = semget(key, 0, 0);
    if(sem_id == -1){
        log_pwarn("Cannot find semaphore set (key=%ld)", (long)key);
        return -1;
    }
    return sem_connect_id(sem,sem_id);
}

int sem_op(const sem_struct *sem, int sem_num, short delta, short flags){
    if(sem == NULL || sem_num < 0 || sem_num >= sem->count || sem->id < 0){
        errno = EINVAL;
        return -1;
    }
    struct sembuf op;
    op.sem_flg = flags;
    op.sem_num = (unsigned short)sem_num;
    op.sem_op = delta;
    if(semop(sem->id, &op, 1) == -1){
        if(errno != EINTR && errno != EAGAIN){
            log_pwarn("Semaphore operation failed (id=%d, num=%d, delta=%d)", sem->id, sem_num, (int)delta);
        }
        return -1;
    }
    return 0;
}

int sem_down(const sem_struct *sem, int sem_num, short flags){
    return sem_op(sem, sem_num, -1, flags);
}

int sem_up(const sem_struct *sem, int sem_num, short flags){
    return sem_op(sem, sem_num, 1, flags);
}

int sem_setval(const sem_struct *sem, int sem_num, int val){
    if(sem == NULL || sem_num < 0 || sem_num >= sem->count || val < 0 || sem->id < 0){
        errno = EINVAL;
        return -1;
    }
    union semun arg;
    arg.val = val;
    if(semctl(sem->id, sem_num, SETVAL, arg) == -1){
        log_pwarn("Cannot change semaphore value (id=%d, num=%d, val=%d)", sem->id, sem_num, val);
        return -1;
    }
    return 0;
}

int sem_destroy(sem_struct *sem){
    if(sem == NULL){
        errno = EINVAL;
        return -1;
    }
    int sem_id = sem->id;
    sem->id = -1;
    sem->count = 0;
    if(sem_id >= 0){
        if(semctl(sem_id, 0, IPC_RMID) == -1 && errno != EINVAL && errno != EIDRM){
            log_pwarn("Cannot remove semaphore set (id=%d)", sem_id);
            return -1;
        }
    }
    return 0;
}

