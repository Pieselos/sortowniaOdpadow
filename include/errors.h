#pragma once

typedef enum {
    ERR_OK = 0,
    ERR_MSQCREATE,
    ERR_ENV_CHANGE,
    ERR_LOGGER_EXEC
} ErrCode;