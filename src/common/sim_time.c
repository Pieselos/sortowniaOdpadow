#include "sim_time.h"
#include "config.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static SimTime g_sim_time = {
    .real_start_ns = 0,
    .time_scale    = SIM_DEFAULT_SCALE,
    .start_hour    = SIM_DEFAULT_START_HOUR
};

int64_t sim_now_monotonic_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

void sim_time_init(const SimTime *cfg) {
    if (cfg == NULL) {
        g_sim_time.real_start_ns = sim_now_monotonic_ns();
        g_sim_time.time_scale    = SIM_DEFAULT_SCALE;
        g_sim_time.start_hour    = SIM_DEFAULT_START_HOUR;
        return;
    }

    g_sim_time.real_start_ns = (cfg->real_start_ns > 0) ? cfg->real_start_ns : sim_now_monotonic_ns();
    g_sim_time.time_scale    = (cfg->time_scale > 0) ? cfg->time_scale : 1;
    g_sim_time.start_hour    = (cfg->start_hour >= 0 && cfg->start_hour <= 23)
                                   ? cfg->start_hour
                                   : SIM_DEFAULT_START_HOUR;
}

SimTime sim_time_get_config(void) {
    return g_sim_time;
}

int sim_time_export_env(const SimTime *cfg) {
    if (cfg == NULL) {
        errno = EINVAL;
        return -1;
    }

    char buf[32];
    snprintf(buf, sizeof(buf), "%" PRId64, cfg->real_start_ns);
    if (setenv("SIM_START_NS", buf, 1) == -1) {
        return -1;
    }
    snprintf(buf, sizeof(buf), "%d", cfg->time_scale);
    if (setenv("SIM_SCALE", buf, 1) == -1) {
        return -1;
    }
    snprintf(buf, sizeof(buf), "%d", cfg->start_hour);
    if (setenv("SIM_START_HOUR", buf, 1) == -1) {
        return -1;
    }
    return 0;
}

int sim_time_init_from_env(void) {
    const char *env_start = getenv("SIM_START_NS");
    const char *env_scale = getenv("SIM_SCALE");
    const char *env_hour  = getenv("SIM_START_HOUR");

    if (env_start == NULL || env_scale == NULL || env_hour == NULL) {
        sim_time_init(NULL);
        return -1;
    }

    errno = 0;
    char *endptr = NULL;
    long long start_ns = strtoll(env_start, &endptr, 10);
    if (errno != 0 || *env_start == '\0' || *endptr != '\0' || start_ns <= 0) {
        sim_time_init(NULL);
        return -1;
    }

    errno = 0;
    char *end_scale = NULL;
    long scale = strtol(env_scale, &end_scale, 10);
    if (errno != 0 || *env_scale == '\0' || *end_scale != '\0' || scale < 1 || scale > INT_MAX) {
        sim_time_init(NULL);
        return -1;
    }

    errno = 0;
    char *end_hour = NULL;
    long hour = strtol(env_hour, &end_hour, 10);
    if (errno != 0 || *env_hour == '\0' || *end_hour != '\0' || hour < 0 || hour > 23) {
        sim_time_init(NULL);
        return -1;
    }

    SimTime parsed = {
        .real_start_ns = (int64_t)start_ns,
        .time_scale    = (int)scale,
        .start_hour    = (int)hour
    };
    sim_time_init(&parsed);
    return 0;
}

double sim_now_sec(void) {
    if (g_sim_time.real_start_ns == 0) {
        g_sim_time.real_start_ns = sim_now_monotonic_ns();
    }
    int64_t elapsed_real_ns = sim_now_monotonic_ns() - g_sim_time.real_start_ns;
    if (elapsed_real_ns < 0) {
        elapsed_real_ns = 0;
    }
    double elapsed_sim_sec = ((double)elapsed_real_ns * g_sim_time.time_scale) / 1e9;
    return (double)((long)g_sim_time.start_hour * 3600L) + elapsed_sim_sec;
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
    int64_t real_ns = (int64_t)((sim_seconds * 1e9) / g_sim_time.time_scale);
    if (real_ns <= 0) {
        return 0;
    }
    struct timespec req = {
        .tv_sec  = real_ns / 1000000000LL,
        .tv_nsec = real_ns % 1000000000LL
    };
    return nanosleep(&req, NULL);
}
