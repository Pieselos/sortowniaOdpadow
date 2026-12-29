#include "logger.h"
#include "config.h"
#include "ipc.h"
#include "errors.h"
#include "sim_time.h"
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <time.h>
#include <signal.h>
#include <errno.h>


static volatile sig_atomic_t g_running = 1;

static void handle_stop(int sig) {
    (void)sig;
    g_running = 0;
}

int main(){
    log_set_role(ROLE_LOGGER);
    sim_time_init_from_env();

    // signal handling init (SIGTERM -> clean shutdown)
    struct sigaction sa = {0};
    sa.sa_handler = handle_stop;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if(sigaction(SIGTERM, &sa, NULL) == -1){
        log_pfatal("Cannot register SIGTERM handler");
        exit(ERR_SIGNAL);
    }

    // ignore SIGINT so we can drain mq 
    struct sigaction sa_ign = {0};
    sa_ign.sa_handler = SIG_IGN;
    sigemptyset(&sa_ign.sa_mask);
    sa_ign.sa_flags = 0;
    if(sigaction(SIGINT, &sa_ign, NULL) == -1){
        log_pfatal("Cannot ignore SIGINT");
        exit(ERR_SIGNAL);
    }

    // mq init
    mq_struct mq_logger;
    mq_logger.fd = -1;
    mq_logger.name[0] = '\0';

    

    const char* name = getenv("LOGGER_MQ");
    if(name == NULL){
        log_fatal("No LOGGER_MQ env. Cannot open mq");
        exit(ERR_NOENV);
    }
    if(mq_connect(&mq_logger, name, O_RDONLY) == -1){
        exit(ERR_MSQCONNECT);
    }
    // log file init: logs/YYYY-MM-DD_HH-MM-SS_sortownia_odpadow.log
    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);

    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d_%H-%M-%S", &tm_now);

    char log_path[128];
    snprintf(log_path, sizeof(log_path), "%s%s_sortownia_odpadow.log", LOG_PATH, timestamp);

    int log_fd = open(log_path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if(log_fd == -1){
        log_pfatal("Cannot open log file '%s'", log_path);
        mq_disconnect(&mq_logger);
        exit(ERR_LOG_OPEN);
    }

    FILE *log_file = fdopen(log_fd, "a");
    if(log_file == NULL){
        log_pfatal("Cannot wrap log file descriptor '%s'", log_path);
        close(log_fd);
        mq_disconnect(&mq_logger);
        exit(ERR_LOG_OPEN);
    }

    log_stdout("Zaczalem dzialac (plik=%s)", log_path);

    // main loop: blocking mq_read() sleeps at 0% CPU until a message or SIGTERM arrives
    char buffer[MAX_MSG_SIZE + 1];
    while(g_running){
        ssize_t bytes = mq_read(&mq_logger, buffer, sizeof(buffer));
        if(bytes >= 0){
            fprintf(log_file, "%s\n", buffer);
            fflush(log_file);
        } else if(errno == EINTR){
            continue;
        } else {
            break;
        }
    }

    // drain remaining messages left in the queue before SIGTERM
    struct mq_attr attr;
    if(mq_getattr(mq_logger.fd, &attr) == 0){
        // Adds nonblock so if 
        attr.mq_flags |= O_NONBLOCK;
        if(mq_setattr(mq_logger.fd, &attr, NULL) == 0){
            while(mq_read(&mq_logger, buffer, sizeof(buffer)) >= 0){
                fprintf(log_file, "%s\n", buffer);
            }
            fflush(log_file);
        }
    }

    log_stdout("Koncze prace");
    fclose(log_file);
    mq_disconnect(&mq_logger);
    return 0;
}

