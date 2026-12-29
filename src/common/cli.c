#include "cli.h"
#include "config.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

void sim_config_init_defaults(SimConfig *cfg) {
    cfg->time_scale      = SIM_DEFAULT_SCALE;
    cfg->start_hour      = SIM_DEFAULT_START_HOUR;
    cfg->end_hour        = SIM_DEFAULT_END_HOUR;
    cfg->truck_count     = SIM_DEFAULT_TRUCK_COUNT;
    cfg->truck_max_mass  = SIM_DEFAULT_TRUCK_MAX_MASS;
    cfg->truck_max_vol   = SIM_DEFAULT_TRUCK_MAX_VOL;
    cfg->belt1_max_vol   = SIM_DEFAULT_BELT1_MAX_VOL;
    cfg->belt1_max_mass  = SIM_DEFAULT_BELT1_MAX_MASS;
    cfg->hazard_truck_max_mass = SIM_DEFAULT_HAZARD_TRUCK_MAX_MASS;
    cfg->hazard_truck_max_vol  = SIM_DEFAULT_HAZARD_TRUCK_MAX_VOL;
    cfg->unload_min_sec  = SIM_DEFAULT_UNLOAD_MIN_SEC;
    cfg->unload_max_sec  = SIM_DEFAULT_UNLOAD_MAX_SEC;
    cfg->sort_min_sec    = SIM_DEFAULT_SORT_MIN_SEC;
    cfg->sort_max_sec    = SIM_DEFAULT_SORT_MAX_SEC;
}

void sim_config_print_usage(const char *prog) {
    fprintf(stderr,
        "Uzycie: %s [opcje]\n"
        "\n"
        "Opcje:\n"
        "  -s, --tscale <N>       Przyspieszenie czasu (>= 1, domyslnie: %d)\n"
        "      --tp <H>           Godzina otwarcia Tp (0..23, domyslnie: %d)\n"
        "      --tk <H>           Godzina zamkniecia Tk (1..24, Tk > Tp, domyslnie: %d)\n"
        "  -S, --trucks <N>       Liczba smieciarek S (1..%d, domyslnie: %d)\n"
        "  -M, --truck-mass <N>   Ladownosc smieciarki M (>= %d, domyslnie: %d)\n"
        "  -P, --truck-vol <N>    Pojemnosc smieciarki P (>= %d, domyslnie: %d)\n"
        "  -K, --belt-vol <N>     Maks. objetosc tasmy 1 K (>= %d, domyslnie: %d)\n"
        "  -B, --belt-mass <N>    Udzwig tasmy 1 M_belt (>= %d, K*6 > M_belt, domyslnie: %d)\n"
        "  -W, --hazard-mass <N>  Ladownosc ciezarowki P4 W (>= %d, domyslnie: %d)\n"
        "  -V, --hazard-vol <N>   Pojemnosc ciezarowki P4 V (>= %d, domyslnie: %d)\n"
        "      --unload-min <S>   Min. czas wrzucenia odpadu [s sym.] (>= 0, domyslnie: %d)\n"
        "      --unload-max <S>   Maks. czas wrzucenia odpadu [s sym.] (>= min, domyslnie: %d)\n"
        "      --sort-min <S>     Min. czas sortowania odpadu [s sym.] (>= 0, domyslnie: %d)\n"
        "      --sort-max <S>     Maks. czas sortowania odpadu [s sym.] (>= min, domyslnie: %d)\n"
        "  -h, --help             Pokaz te pomoc\n",
        prog,
        SIM_DEFAULT_SCALE,
        SIM_DEFAULT_START_HOUR,
        SIM_DEFAULT_END_HOUR,
        MAX_TRUCKS, SIM_DEFAULT_TRUCK_COUNT,
        MAX_WASTE_UNIT_SIZE, SIM_DEFAULT_TRUCK_MAX_MASS,
        MAX_WASTE_UNIT_SIZE, SIM_DEFAULT_TRUCK_MAX_VOL,
        MAX_WASTE_UNIT_SIZE, SIM_DEFAULT_BELT1_MAX_VOL,
        MAX_WASTE_UNIT_SIZE, SIM_DEFAULT_BELT1_MAX_MASS,
        MAX_WASTE_UNIT_SIZE, SIM_DEFAULT_HAZARD_TRUCK_MAX_MASS,
        MAX_WASTE_UNIT_SIZE, SIM_DEFAULT_HAZARD_TRUCK_MAX_VOL,
        SIM_DEFAULT_UNLOAD_MIN_SEC,
        SIM_DEFAULT_UNLOAD_MAX_SEC,
        SIM_DEFAULT_SORT_MIN_SEC,
        SIM_DEFAULT_SORT_MAX_SEC
    );
}

static int parse_int_strict(const char *str, int *out) {
    if (str == NULL || *str == '\0') {
        return -1;
    }
    errno = 0;
    char *endptr = NULL;
    long val = strtol(str, &endptr, 10);
    if (errno != 0 || *endptr != '\0' || val < INT_MIN || val > INT_MAX) {
        return -1;
    }
    *out = (int)val;
    return 0;
}

static int match_int_opt(
    int argc,
    char *argv[],
    int *idx,
    const char *short_opt,
    const char *long_opt,
    int *out,
    int *matched
) {
    const char *arg = argv[*idx];
    const char *val_str = NULL;

    if ((short_opt != NULL && strcmp(arg, short_opt) == 0) ||
        strcmp(arg, long_opt) == 0) {
        if (*idx + 1 >= argc) {
            fprintf(stderr, "Blad: opcja %s wymaga wartosci.\n", arg);
            return -1;
        }
        val_str = argv[++(*idx)];
    } else {
        size_t long_len = strlen(long_opt);
        if (strncmp(arg, long_opt, long_len) == 0 && arg[long_len] == '=') {
            val_str = arg + long_len + 1;
        } else {
            *matched = 0;
            return 0;
        }
    }

    *matched = 1;
    if (parse_int_strict(val_str, out) == -1) {
        fprintf(stderr, "Blad: niepoprawna liczba '%s' dla opcji %s.\n", val_str, long_opt);
        return -1;
    }
    return 0;
}

static int validate_config(const SimConfig *cfg) {
    if (cfg->time_scale < 1) {
        fprintf(stderr, "Blad: --tscale musi byc >= 1 (podano: %d).\n", cfg->time_scale);
        return -1;
    }
    if (cfg->start_hour < 0 || cfg->start_hour > 23) {
        fprintf(stderr, "Blad: --tp musi byc w zakresie 0..23 (podano: %d).\n", cfg->start_hour);
        return -1;
    }
    if (cfg->end_hour < 1 || cfg->end_hour > 24 || cfg->end_hour <= cfg->start_hour) {
        fprintf(stderr, "Blad: --tk musi byc w zakresie 1..24 i wieksze od --tp (Tp=%d, Tk=%d).\n",
                cfg->start_hour, cfg->end_hour);
        return -1;
    }
    if (cfg->truck_count < 1 || cfg->truck_count > MAX_TRUCKS) {
        fprintf(stderr, "Blad: --trucks (S) musi byc w zakresie 1..%d (podano: %d).\n",
                MAX_TRUCKS, cfg->truck_count);
        return -1;
    }

    /* Total processes: sortownia + logger + kasa + dyspozytor + P4 + P1..P3 + S trucks */
    long total_procs = (long)cfg->truck_count + SORTER_COUNT + 5L;
#ifdef RLIMIT_NPROC
    struct rlimit rl;
    if (getrlimit(RLIMIT_NPROC, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY &&
        (rlim_t)total_procs > rl.rlim_cur) {
        fprintf(stderr,
                "Blad: wymagana liczba procesow (%ld) przekracza limit RLIMIT_NPROC (%lu).\n",
                total_procs, (unsigned long)rl.rlim_cur);
        return -1;
    }
#else
    long max_procs = sysconf(_SC_CHILD_MAX);
    if (max_procs > 0 && total_procs > max_procs) {
        fprintf(stderr,
                "Blad: wymagana liczba procesow (%ld) przekracza limit procesow uzytkownika (%ld).\n",
                total_procs, max_procs);
        return -1;
    }
#endif
    if (cfg->truck_max_mass < MAX_WASTE_UNIT_SIZE) {
        fprintf(stderr, "Blad: --truck-mass (M) musi byc >= %d (podano: %d).\n",
                MAX_WASTE_UNIT_SIZE, cfg->truck_max_mass);
        return -1;
    }
    if (cfg->truck_max_vol < MAX_WASTE_UNIT_SIZE) {
        fprintf(stderr, "Blad: --truck-vol (P) musi byc >= %d (podano: %d).\n",
                MAX_WASTE_UNIT_SIZE, cfg->truck_max_vol);
        return -1;
    }
    if (cfg->belt1_max_vol < MAX_WASTE_UNIT_SIZE) {
        fprintf(stderr, "Blad: --belt-vol (K) musi byc >= %d (podano: %d).\n",
                MAX_WASTE_UNIT_SIZE, cfg->belt1_max_vol);
        return -1;
    }
    if (cfg->belt1_max_mass < MAX_WASTE_UNIT_SIZE) {
        fprintf(stderr, "Blad: --belt-mass (M_belt) musi byc >= %d (podano: %d).\n",
                MAX_WASTE_UNIT_SIZE, cfg->belt1_max_mass);
        return -1;
    }
    if (cfg->belt1_max_vol * MAX_WASTE_UNIT_SIZE <= cfg->belt1_max_mass) {
        fprintf(stderr, "Blad: tasma 1 musi spelniac warunek K * %d > M_belt (K=%d, M_belt=%d).\n",
                MAX_WASTE_UNIT_SIZE, cfg->belt1_max_vol, cfg->belt1_max_mass);
        return -1;
    }
    if (cfg->hazard_truck_max_mass < MAX_WASTE_UNIT_SIZE) {
        fprintf(stderr, "Blad: --hazard-mass (W) musi byc >= %d (podano: %d).\n",
                MAX_WASTE_UNIT_SIZE, cfg->hazard_truck_max_mass);
        return -1;
    }
    if (cfg->hazard_truck_max_vol < MAX_WASTE_UNIT_SIZE) {
        fprintf(stderr, "Blad: --hazard-vol (V) musi byc >= %d (podano: %d).\n",
                MAX_WASTE_UNIT_SIZE, cfg->hazard_truck_max_vol);
        return -1;
    }
    if (cfg->unload_min_sec < 0 || cfg->unload_max_sec < cfg->unload_min_sec) {
        fprintf(stderr, "Blad: wymagane 0 <= --unload-min <= --unload-max (podano: %d..%d).\n",
                cfg->unload_min_sec, cfg->unload_max_sec);
        return -1;
    }
    if (cfg->sort_min_sec < 0 || cfg->sort_max_sec < cfg->sort_min_sec) {
        fprintf(stderr, "Blad: wymagane 0 <= --sort-min <= --sort-max (podano: %d..%d).\n",
                cfg->sort_min_sec, cfg->sort_max_sec);
        return -1;
    }
    return 0;
}

int sim_config_parse_args(int argc, char *argv[], SimConfig *cfg, int *show_help) {
    *show_help = 0;
    sim_config_init_defaults(cfg);

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            *show_help = 1;
            return 0;
        }

        int matched = 0;
        if (match_int_opt(argc, argv, &i, "-s", "--tscale", &cfg->time_scale, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, NULL, "--tp", &cfg->start_hour, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, NULL, "--tk", &cfg->end_hour, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, "-S", "--trucks", &cfg->truck_count, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, "-M", "--truck-mass", &cfg->truck_max_mass, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, "-P", "--truck-vol", &cfg->truck_max_vol, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, "-K", "--belt-vol", &cfg->belt1_max_vol, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, "-B", "--belt-mass", &cfg->belt1_max_mass, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, "-W", "--hazard-mass", &cfg->hazard_truck_max_mass, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, "-V", "--hazard-vol", &cfg->hazard_truck_max_vol, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, NULL, "--unload-min", &cfg->unload_min_sec, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, NULL, "--unload-max", &cfg->unload_max_sec, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, NULL, "--sort-min", &cfg->sort_min_sec, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        if (match_int_opt(argc, argv, &i, NULL, "--sort-max", &cfg->sort_max_sec, &matched) == -1) {
            return -1;
        }
        if (matched) continue;

        fprintf(stderr, "Blad: nieznany argument '%s'. Uzyj --help.\n", argv[i]);
        return -1;
    }

    return validate_config(cfg);
}
