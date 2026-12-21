#pragma once
#include <sys/types.h>  
#include <mqueue.h>     

#define MAX_MSG_SIZE 512
#define MAX_MSG_COUNT 100
#define MQ_NAME_LEN 128
#define LOG_PATH "./logs/"

/* Czas symulacji */
#define SIM_DEFAULT_START_HOUR 6   /* Tp - godzina otwarcia */
#define SIM_DEFAULT_END_HOUR   18  /* Tk - godzina zamkniecia */
#define SIM_DEFAULT_SCALE      1   /* domyslne przyspieszenie (1x) */

