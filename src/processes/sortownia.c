#include "sortownia.h"
#include "cli.h"
#include "errors.h"
#include "config.h"
#include "ipc.h"
#include "logger.h"
#include "process.h"
#include "sim_time.h"
#include "types.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static void child_pids_init(ChildPids *pids, int truck_count) {
    pids->logger = (pid_t)-1;
    pids->kasa = (pid_t)-1;
    pids->dyspozytor = (pid_t)-1;
    pids->pracownik_p4 = (pid_t)-1;
    pids->truck_count = truck_count;

    for (int i = 0; i < SORTER_COUNT; i++) {
        pids->pracownik[i] = (pid_t)-1;
    }
    for (int i = 0; i < MAX_TRUCKS; i++) {
        pids->smieciarka[i] = (pid_t)-1;
    }
}

int main(int argc, char *argv[]) {
    SimConfig cfg;
    int show_help = 0;
    if (sim_config_parse_args(argc, argv, &cfg, &show_help) == -1) {
        sim_config_print_usage(argv[0]);
        exit(ERR_INVALID_ARG);
    }
    if (show_help) {
        sim_config_print_usage(argv[0]);
        return ERR_OK;
    }

    ChildPids pids;
    child_pids_init(&pids, cfg.truck_count);

    SimTime sim_t = {
        .real_start_ns = sim_now_monotonic_ns(),
        .time_scale    = cfg.time_scale,
        .start_hour    = cfg.start_hour
    };
    sim_time_init(&sim_t);
    if (sim_time_export_env(&sim_t) == -1) {
        perror("Cannot export simulation time env");
        exit(ERR_ENV_CHANGE);
    }

    mq_struct logger_mq;
    if (mq_create(&logger_mq) == -1) {
        perror("Cannot create logger mq");
        exit(ERR_MSQCREATE);
    }
    if (log_client_init(logger_mq.name) == -1) {
        perror("Cannot init log client for main");
        mq_destroy(&logger_mq);
        exit(ERR_MSQCONNECT);
    }
    log_event(
        ROLE_SORTOWNIA,
        "Start (skala=%dx, Tp=%d, Tk=%d, S=%d, M=%d, P=%d, K=%d, M_belt=%d, W=%d, V=%d, unload=%d..%ds, sort=%d..%ds)",
        cfg.time_scale,
        cfg.start_hour,
        cfg.end_hour,
        cfg.truck_count,
        cfg.truck_max_mass,
        cfg.truck_max_vol,
        cfg.belt1_max_vol,
        cfg.belt1_max_mass,
        cfg.hazard_truck_max_mass,
        cfg.hazard_truck_max_vol,
        cfg.unload_min_sec,
        cfg.unload_max_sec,
        cfg.sort_min_sec,
        cfg.sort_max_sec
    );
    log_event(ROLE_SORTOWNIA, "Stworzono kolejke %s", logger_mq.name);

    if (setenv("LOGGER_MQ", logger_mq.name, 1) == -1) {
        perror("Cannot change env value");
        log_client_close();
        mq_destroy(&logger_mq);
        exit(ERR_ENV_CHANGE);
    }

    char *logger_args[] = {"logger", NULL};
    pids.logger = spawn_process("./logger", logger_args);
    if (pids.logger == (pid_t)-1) {
        log_client_close();
        mq_destroy(&logger_mq);
        exit(ERR_LOGGER_EXEC);
    }
    log_event(ROLE_SORTOWNIA, "Uruchomiono proces logger (pid=%d)", (int)pids.logger);

    /*
     * TODO: uruchomic pozostale procesy i zapisac ich PID-y w `pids`:
     *   - pids.kasa
     *   - pids.pracownik[0 .. SORTER_COUNT - 1]
     *   - pids.pracownik_p4
     *   - pids.smieciarka[0 .. cfg.truck_count - 1]
     *   - pids.dyspozytor
     * a nastepnie najpierw poczekac na ich zakonczenie przed zatrzymaniem loggera.
     */
    sleep(1);
    log_event(ROLE_SORTOWNIA, "Zamykam symulacje");
    log_client_close();
    if (pids.logger > 0) {
        kill(pids.logger, SIGTERM);
        waitpid(pids.logger, NULL, 0);
        pids.logger = (pid_t)-1;
    }
    mq_destroy(&logger_mq);
    log_stdout(ROLE_SORTOWNIA, "Usunieto kolejke");
    return ERR_OK;
}
