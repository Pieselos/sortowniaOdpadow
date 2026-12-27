#pragma once

typedef enum ErrCode {
    ERR_OK = 0,
    ERR_MSQCREATE,
    ERR_MSQCONNECT,
    ERR_ENV_CHANGE,
    ERR_LOGGER_EXEC,
    ERR_NOENV,
    ERR_LOG_OPEN,
    ERR_SIGNAL,
    ERR_INVALID_ARG,
    ERR_ALLOC
} ErrCode;