#pragma once

#include <stdbool.h>
#include "types.h"

/**
 * @brief Bufor cykliczny (ring buffer) przechowywany w pamieci dzielonej (SHM).
 *
 * Obie tasmy (tasma 1 i tasma 2) uzywaja tych samych limitow: max_vol = K, max_mass = M_belt
 * (0 w polu max_vol/max_mass oznacza opcjonalny brak limitu).
 */
typedef struct {
    int capacity;          /* liczba slotow w tablicy items[] */
    int head;              /* indeks odczytu (konsument) */
    int tail;              /* indeks zapisu (producent) */
    int count;             /* biezaca liczba elementow na tasmie */
    int curr_vol;          /* biezaca suma objetosci na tasmie */
    int curr_mass;         /* biezaca suma masy na tasmie */
    int max_vol;           /* limit objetosci K (0 = bez limitu) */
    int max_mass;          /* limit masy M_belt (0 = bez limitu) */
    int waiting_producers; /* liczba producentow czekajacych na miejsce (jeśli ) */
    bool closed;           /* true po sygnale 3 (brak nowych dostaw) */
    WasteItem items[];     /* flexible array member — rozmiar przydzielany w shmget() */
} BeltBuffer;
