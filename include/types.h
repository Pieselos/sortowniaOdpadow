#pragma once

#include <sys/types.h>
#include <stdbool.h>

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
    pid_t driver_pid;
} WasteItem;

typedef struct WasteSpec {
    const char *name;
    int v;
    int m;
    int price_grosze;
    bool hazardous;
} WasteSpec;

/**
 * @brief Returns a pointer to the static specification of a waste type (volume, mass, price, hazardous).
 * @param type Waste type from enum wasteType.
 * @return Pointer to WasteSpec, or NULL if type is out of range.
 */
const WasteSpec *waste_get_spec(wasteType type);