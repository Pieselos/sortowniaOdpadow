#pragma once

#include "sortownia.h"

/**
 * @brief Initializes SimConfig with default values from config.h.
 */
void sim_config_init_defaults(SimConfig *cfg);

/**
 * @brief Prints CLI usage and available simulation options to stderr.
 */
void sim_config_print_usage(const char *prog);

/**
 * @brief Parses and validates command-line arguments into cfg.
 * @param show_help Set to 1 if -h/--help was requested (caller should print usage and exit 0).
 * @return 0 on success, or -1 on invalid argument/configuration.
 */
int sim_config_parse_args(int argc, char *argv[], SimConfig *cfg, int *show_help);
