#include "sim_time.h"
#include "config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int64_t g_real_start_ns = 0;
static int     g_time_scale    = SIM_DEFAULT_SCALE;
static long    g_sim_start_sec = (long)SIM_DEFAULT_START_HOUR * 3600L;

int64_t sim_now_monotonic_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

void sim_time_init(int64_t real_start_ns, int time_scale, int start_hour) {
    g_real_start_ns = (real_start_ns > 0) ? real_start_ns : sim_now_monotonic_ns();
    g_time_scale    = (time_scale > 0) ? time_scale : 1;
    g_sim_start_sec = (long)start_hour * 3600L;
}

int sim_time_init_from_env(void) {
    const char *env_start = getenv("SIM_START_NS");
    const char *env_scale = getenv("SIM_SCALE");
    const char *env_hour  = getenv("SIM_START_HOUR");

    if (env_start == NULL || env_scale == NULL || env_hour == NULL) {
        sim_time_init(sim_now_monotonic_ns(), SIM_DEFAULT_SCALE, SIM_DEFAULT_START_HOUR);
        return -1;
    }

    char *endptr = NULL;
    long long start_ns = strtoll(env_start, &endptr, 10);
    if (*env_start == '\0' || *endptr != '\0' || start_ns <= 0) {
        sim_time_init(sim_now_monotonic_ns(), SIM_DEFAULT_SCALE, SIM_DEFAULT_START_HOUR);
        return -1;
    }

    int scale = atoi(env_scale);
    int hour  = atoi(env_hour);
    sim_time_init((int64_t)start_ns, scale, hour);
    return 0;
}

double sim_now_sec(void) {
    if (g_real_start_ns == 0) {
        g_real_start_ns = sim_now_monotonic_ns();
    }
    int64_t elapsed_real_ns = sim_now_monotonic_ns() - g_real_start_ns;
    if (elapsed_real_ns < 0) {
        elapsed_real_ns = 0;
    }
    double elapsed_sim_sec = ((double)elapsed_real_ns * g_time_scale) / 1e9;
    return (double)g_sim_start_sec + elapsed_sim_sec;
}

void sim_format_time(char *buf, size_t size) {
    long total = (long)sim_now_sec();
    int day = (int)(total / 86400L) + 1;
    int h   = (int)((total / 3600L) % 24L);
    int m   = (int)((total % 3600L) / 60L);
    int s   = (int)(total % 60L);
    snprintf(buf, size, "D%d %02d:%02d:%02d", day, h, m, s);
}

int sim_current_day(void) {
    return (int)((long)sim_now_sec() / 86400L) + 1;
}

long sim_sec_of_day(void) {
    return (long)sim_now_sec() % 86400L;
}

int sim_sleep_sec(double sim_seconds) {
    if (sim_seconds <= 0.0) {
        return 0;
    }
    int64_t real_ns = (int64_t)((sim_seconds * 1e9) / g_time_scale);
    if (real_ns <= 0) {
        return 0;
    }
    struct timespec req = {
        .tv_sec  = real_ns / 1000000000LL,
        .tv_nsec = real_ns % 1000000000LL
    };
    return nanosleep(&req, NULL);
}
