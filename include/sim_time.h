#pragma once

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Returns current CLOCK_MONOTONIC timestamp in nanoseconds.
 */
int64_t sim_now_monotonic_ns(void);

/**
 * @brief Initializes the simulation clock for the current process.
 * @param real_start_ns Reference CLOCK_MONOTONIC start timestamp (ns).
 * @param time_scale Speed multiplier (e.g. 1, 10, 100, 500). Values <= 0 default to 1.
 * @param start_hour Opening hour Tp (0..23).
 */
void sim_time_init(int64_t real_start_ns, int time_scale, int start_hour);

/**
 * @brief Initializes the simulation clock from SIM_START_NS, SIM_SCALE, and SIM_START_HOUR env vars.
 * @return 0 if all env vars were present and valid, or -1 if fallback defaults were used.
 */
int sim_time_init_from_env(void);

/**
 * @brief Returns current simulation time in seconds since day 1 00:00:00.
 */
double sim_now_sec(void);

/**
 * @brief Formats current simulation time as "D<day> HH:MM:SS".
 * @param buf Destination buffer.
 * @param size Buffer size in bytes.
 */
void sim_format_time(char *buf, size_t size);

/**
 * @brief Returns current 1-based simulation day number.
 */
int sim_current_day(void);

/**
 * @brief Returns elapsed seconds within the current simulation day (0..86399).
 */
long sim_sec_of_day(void);

/**
 * @brief Sleeps for the given duration in simulation seconds (scaled by time_scale via nanosleep).
 * @param sim_seconds Duration in simulation seconds.
 * @return 0 on full sleep, or -1 on error/interruption (errno == EINTR).
 */
int sim_sleep_sec(double sim_seconds);
