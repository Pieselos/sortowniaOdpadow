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

static int child_pids_init(ChildPids *pids, int truck_count) {
    pids->logger = (pid_t)-1;
    pids->kasa = (pid_t)-1;
    pids->dyspozytor = (pid_t)-1;
    pids->pracownik_p4 = (pid_t)-1;
    pids->smieciarka = NULL;
    pids->truck_count = 0;

    for (int i = 0; i < SORTER_COUNT; i++) {
        pids->pracownik[i] = (pid_t)-1;
    }

    pids->smieciarka = calloc((size_t)truck_count, sizeof(pid_t));
    if (pids->smieciarka == NULL) {
        return -1;
    }
    pids->truck_count = truck_count;
    for (int i = 0; i < truck_count; i++) {
        pids->smieciarka[i] = (pid_t)-1;
    }
    return 0;
}

static void child_pids_free(ChildPids *pids) {
    free(pids->smieciarka);
    pids->smieciarka = NULL;
    pids->truck_count = 0;
}

int main(int argc, char *argv[]) {
    log_set_role(ROLE_SORTOWNIA);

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
    if (child_pids_init(&pids, cfg.truck_count) == -1) {
        log_pfatal("Cannot allocate truck PID array (S=%d)", cfg.truck_count);
        exit(ERR_ALLOC);
    }

    SimTime sim_t = {
        .real_start_ns = sim_now_monotonic_ns(),
        .time_scale    = cfg.time_scale,
        .start_hour    = cfg.start_hour
    };
    sim_time_init(&sim_t);
    if (sim_time_export_env(&sim_t) == -1) {
        log_pfatal("Cannot export simulation time env");
        child_pids_free(&pids);
        exit(ERR_ENV_CHANGE);
    }

    mq_struct logger_mq;
    if (mq_create(&logger_mq, "/sortownia_logger", MAX_MSG_SIZE, MAX_MSG_COUNT) == -1) {
        log_pfatal("Cannot create logger mq");
        child_pids_free(&pids);
        exit(ERR_MSQCREATE);
    }
    if (log_client_init(logger_mq.name) == -1) {
        log_pfatal("Cannot init log client for main");
        mq_destroy(&logger_mq);
        child_pids_free(&pids);
        exit(ERR_MSQCONNECT);
    }
    log_event(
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
    log_event("Stworzono kolejke %s", logger_mq.name);

    if (setenv("LOGGER_MQ", logger_mq.name, 1) == -1) {
        log_pfatal("Cannot set LOGGER_MQ env");
        log_client_close();
        mq_destroy(&logger_mq);
        child_pids_free(&pids);
        exit(ERR_ENV_CHANGE);
    }

    char *logger_args[] = {"logger", NULL};
    pids.logger = spawn_process("./logger", logger_args);
    if (pids.logger == (pid_t)-1) {
        log_client_close();
        mq_destroy(&logger_mq);
        child_pids_free(&pids);
        exit(ERR_LOGGER_EXEC);
    }
    log_event("Uruchomiono proces logger (pid=%d)", (int)pids.logger);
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
    log_event("Zamykam symulacje");
    log_client_close();
    if (pids.logger > 0) {
        kill(pids.logger, SIGTERM);
        waitpid(pids.logger, NULL, 0);
        pids.logger = (pid_t)-1;
    }
    mq_destroy(&logger_mq);
    child_pids_free(&pids);
    log_stdout("Usunieto kolejke");
    return ERR_OK;
}
