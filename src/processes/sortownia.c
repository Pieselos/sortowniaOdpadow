#include "sortownia.h"
#include "errors.h"
#include "config.h"
#include "ipc.h"
#include "logger.h"
#include "process.h"
#include "sim_time.h"
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static int export_sim_time_env(int64_t start_ns, int scale, int start_hour) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%" PRId64, start_ns);
    if (setenv("SIM_START_NS", buf, 1) == -1) {
        return -1;
    }
    snprintf(buf, sizeof(buf), "%d", scale);
    if (setenv("SIM_SCALE", buf, 1) == -1) {
        return -1;
    }
    snprintf(buf, sizeof(buf), "%d", start_hour);
    if (setenv("SIM_START_HOUR", buf, 1) == -1) {
        return -1;
    }
    return 0;
}

int main(int argc, char *argv[]){
    int time_scale = SIM_DEFAULT_SCALE;
    if (argc > 1) {
        int parsed = atoi(argv[1]);
        if (parsed > 0) {
            time_scale = parsed;
        }
    }

    int64_t sim_start_ns = sim_now_monotonic_ns();
    sim_time_init(sim_start_ns, time_scale, SIM_DEFAULT_START_HOUR);
    if (export_sim_time_env(sim_start_ns, time_scale, SIM_DEFAULT_START_HOUR) == -1) {
        perror("Cannot export simulation time env");
        exit(ERR_ENV_CHANGE);
    }

    mq_struct logger_mq;
    if(mq_create(&logger_mq) == -1){
        exit(ERR_MSQCREATE);
    }
    if(log_client_init(logger_mq.name) == -1){
        mq_destroy(&logger_mq);
        exit(ERR_MSQCONNECT);
    }
    log_event(ROLE_SORTOWNIA, "Stworzono kolejke %s (skala=%dx)", logger_mq.name, time_scale);

    if(setenv("LOGGER_MQ", logger_mq.name, 1) == -1){
        perror("Cannot change env value");
        log_client_close();
        mq_destroy(&logger_mq);
        exit(ERR_ENV_CHANGE);
    }

    char *logger_args[] = {"logger", NULL};
    pid_t pid_logger = spawn_process("./logger", logger_args);

    if(pid_logger == (pid_t)-1){
        log_client_close();
        mq_destroy(&logger_mq);
        exit(ERR_LOGGER_EXEC);
    }
    log_event(ROLE_SORTOWNIA, "Uruchomiono proces logger (pid=%d)", (int)pid_logger);

    // TODO: uruchomic pozostale procesy i najpierw poczekac na ich zakonczenie
    sleep(1);
    log_event(ROLE_SORTOWNIA, "Zamykam symulacje");
    log_client_close();
    kill(pid_logger, SIGTERM);
    waitpid(pid_logger, NULL, 0);
    mq_destroy(&logger_mq);
    log_stdout(ROLE_SORTOWNIA, "Usunieto kolejke");
    return 0;
}