#pragma once

#include <sys/types.h>
#include "config.h"

typedef struct {
    int time_scale;       /* mnoznik przyspieszenia czasu */
    int start_hour;       /* Tp - godzina otwarcia */
    int end_hour;         /* Tk - godzina zamkniecia */
    int truck_count;      /* S - liczba smieciarek */
    int truck_max_mass;   /* M - ladownosc smieciarki */
    int truck_max_vol;    /* P - pojemnosc smieciarki */
    int belt1_max_vol;    /* K - maks. objetosc na tasmie 1 */
    int belt1_max_mass;   /* M_belt - maks. masa na tasmie 1 (K * 6 > M_belt) */
    int hazard_max_mass;  /* W - ladownosc ciezarowki P4 */
    int hazard_max_vol;   /* V - pojemnosc ciezarowki P4 */
} SimConfig;

typedef struct {
    pid_t logger;
    pid_t kasa;
    pid_t dyspozytor;
    pid_t pracownik[SORTER_COUNT];  /* P1, P2, P3 */
    pid_t pracownik_p4;
    pid_t smieciarka[MAX_TRUCKS];   /* aktywne indeksy: 0 .. truck_count - 1 */
    int truck_count;
} ChildPids;
