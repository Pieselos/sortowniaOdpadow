#pragma once

#include <stdbool.h>
#include <sys/types.h>

typedef enum wasteType {
    WASTE_A,
    WASTE_B,
    WASTE_C,
    WASTE_D,
    WASTE_E,
    WASTE_F1,
    WASTE_F2,
    WASTE_TYPE_COUNT
} wasteType;

typedef struct WasteItem
{
    wasteType type;
    int driver_id; /* 0 .. S - 1 */
} WasteItem;

typedef struct WasteSpec {
    const char *name;
    int v;
    int m;
    int price_grosze;
    bool hazardous;
} WasteSpec;

/**
 * @brief Per-driver accounting and contract state stored in SharedState.
 */
typedef struct DriverState {
    int id;                 /* 0 .. S - 1 */
    pid_t pid;              /* truck process PID (-1 if not started) */
    int cash_grosze;        /* driver's current cash on hand (grosze) */
    int balance_grosze;     /* unsettled balance at cashier since last settlement (grosze, may be < 0) */
    int last_midday_day;    /* last simulation day settled at midday (0 = never) */
    int last_endday_day;    /* last simulation day settled at end of day (0 = never) */
    bool contract_active;   /* false once contract terminated due to unpaid debt */
} DriverState;

/**
 * @brief Returns a pointer to the static specification of a waste type (volume, mass, price, hazardous).
 * @param type Waste type from enum wasteType.
 * @return Pointer to WasteSpec, or NULL if type is out of range.
 */
const WasteSpec *waste_get_spec(wasteType type);