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