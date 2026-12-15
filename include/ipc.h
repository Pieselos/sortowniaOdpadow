#pragma once
#include <sys/types.h>  
#include <mqueue.h>   
#include "config.h"  

// Message queue

typedef struct {
    mqd_t fd;
    char name[MQ_NAME_LEN];
} mq_struct;

mq_struct mq_create(void);
int mq_destroy(mq_struct *obj);

ssize_t mq_read(const mq_struct *mq, char *buffer, size_t buff_size);
int mq_write(const mq_struct *mq,const char *buffer);    
int mq_write_prio(const mq_struct *mq, const char *buffer, unsigned int priority);    