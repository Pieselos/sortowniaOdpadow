#pragma once
#include <sys/types.h>
#include <mqueue.h>

#define MAX_MSG_SIZE  512
#define MAX_MSG_COUNT 100
#define MQ_NAME_LEN   128
#define LOG_PATH      "./logs/"

/* Czas symulacji */
#define SIM_DEFAULT_START_HOUR 6   /* Tp - godzina otwarcia */
#define SIM_DEFAULT_END_HOUR   18  /* Tk - godzina zamkniecia */
#define SIM_DEFAULT_SCALE      1   /* domyslne przyspieszenie (1x) */

/* Limity strukturalne */
#define MAX_TRUCKS             4096 /* gorny limit CLI dla liczby smieciarek (tablica PID-ow alokowana dynamicznie) */
#define SORTER_COUNT           3   /* P1, P2, P3 */
#define HALL_MAX_TRUCKS        3   /* maks. liczba smieciarek jednoczesnie w hali */
#define MAX_WASTE_UNIT_SIZE    6   /* maks. jednostkowa masa (F2) i objetosc (F1) */

/* Domyslne parametry smieciarek */
#define SIM_DEFAULT_TRUCK_COUNT    6   /* S */
#define SIM_DEFAULT_TRUCK_MAX_MASS 40  /* M (smieciarki) */
#define SIM_DEFAULT_TRUCK_MAX_VOL  30  /* P */
#define DRIVER_MIN_CASH_GROSZE     500
#define DRIVER_MAX_CASH_GROSZE     3000
#define TRUCK_RETURN_MIN_SIM_SEC   600   /* Ti min (10 min sym.) */
#define TRUCK_RETURN_MAX_SIM_SEC   1800  /* Ti max (30 min sym.) */

/* Domyslne parametry tasmy 1 (K * 6 > M_belt) */
#define SIM_DEFAULT_BELT1_MAX_VOL  20  /* K */
#define SIM_DEFAULT_BELT1_MAX_MASS 60  /* M (tasmy) */

/* Domyslne parametry ciezarowki P4 (odpady niebezpieczne F1, F2) */
#define SIM_DEFAULT_HAZARD_TRUCK_MAX_MASS 30   /* W */
#define SIM_DEFAULT_HAZARD_TRUCK_MAX_VOL  30   /* V */
#define P4_RETURN_MIN_SIM_SEC       900  /* Tp (P4) min (15 min sym.) */
#define P4_RETURN_MAX_SIM_SEC       2100 /* Tp (P4) max (35 min sym.) */

/* Domyslne czasy operacji jednostkowych (sekundy czasu symulowanego, 0 = bez opoznienia) */
#define SIM_DEFAULT_UNLOAD_MIN_SEC  5    /* min. czas wrzucenia 1 odpadu na tasme 1 */
#define SIM_DEFAULT_UNLOAD_MAX_SEC  15   /* maks. czas wrzucenia 1 odpadu na tasme 1 */
#define SIM_DEFAULT_SORT_MIN_SEC    30   /* min. czas posortowania 1 odpadu przez P1-P3 */
#define SIM_DEFAULT_SORT_MAX_SEC    45   /* maks. czas posortowania 1 odpadu przez P1-P3 */
