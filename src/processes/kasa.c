#include "config.h"
#include "errors.h"
#include "kasa.h"
#include "logger.h"
#include "sim_time.h"
#include "state.h"
#include "types.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>

static volatile sig_atomic_t g_running = 1;

static void handle_stop(int sig) {
    (void)sig;
    g_running = 0;
}

int main(void) {
    log_set_role(ROLE_KASA);
    sim_time_init_from_env();

    /* SIGTERM -> clean stop; SIGINT -> ignored so parent controls shutdown order */
    struct sigaction sa_stop = {0};
    sa_stop.sa_handler = handle_stop;
    sigemptyset(&sa_stop.sa_mask);
    sa_stop.sa_flags = 0;
    if (sigaction(SIGTERM, &sa_stop, NULL) == -1) {
        log_pfatal("Cannot register SIGTERM handler");
        exit(ERR_SIGNAL);
    }

    struct sigaction sa_ign = {0};
    sa_ign.sa_handler = SIG_IGN;
    sigemptyset(&sa_ign.sa_mask);
    sa_ign.sa_flags = 0;
    if (sigaction(SIGINT, &sa_ign, NULL) == -1) {
        log_pfatal("Cannot ignore SIGINT");
        exit(ERR_SIGNAL);
    }

    const char *logger_mq = getenv("LOGGER_MQ");
    if (logger_mq == NULL) {
        log_fatal("Missing LOGGER_MQ env");
        exit(ERR_NOENV);
    }
    if (log_client_init(logger_mq) == -1) {
        log_pfatal("Cannot connect to logger mq");
        exit(ERR_MSQCONNECT);
    }

    StateHandle state;
    if (state_connect_from_env(&state) == -1) {
        log_pfatal("Cannot connect to SharedState");
        log_client_close();
        exit(ERR_MSQCONNECT);
    }

    KasaHandle kasa;
    if (kasa_connect(&kasa, state.state->kasa_mq_name, state.state->kasa_settle_sem_id, O_RDONLY) == -1) {
        log_pfatal("Cannot connect to cashier IPC");
        state_disconnect(&state);
        log_client_close();
        exit(ERR_MSQCONNECT);
    }

    log_event("Kasa uruchomiona");

    KasaMsg msg;
    while (g_running) {
        if (kasa_recv(&kasa, &msg) == -1) {
            if (errno == EINTR) {
                continue;
            }
            log_pwarn("Failed to receive message in kasa");
            break;
        }

        switch (msg.type) {
            case KASA_MSG_WASTE_REPORT:
                /* TODO: lock state, look up waste_get_spec(msg.waste_type), update drivers[driver_id].balance_grosze */
                break;

            case KASA_MSG_SETTLE_REQ:
                /* TODO: lock state, settle cash_grosze vs balance_grosze, handle debt/contract termination, unlock, kasa_notify_settled() */
                break;

            case KASA_MSG_SHUTDOWN:
                g_running = 0;
                break;

            default:
                log_warn("Unknown KasaMsgType: %d", (int)msg.type);
                break;
        }
    }

    log_event("Kasa konczy prace");
    kasa_disconnect(&kasa);
    state_disconnect(&state);
    log_client_close();
    return ERR_OK;
}
