#pragma once

#include <sys/types.h>
#include <stdbool.h>

typedef enum {
    WASTE_A,
    WASTE_B,
    WASTE_C,
    WASTE_D,
    WASTE_E,
    WASTE_F1,
    WASTE_F2,
    WASTE_TYPE_COUNT
} wasteType;

typedef struct 
{
    wasteType type;
    pid_t driver_pid;
} WasteItem;

typedef struct {
    const char *name;
    int v;
    int m;
    int price_grosze;
    bool hazardous;
} WasteSpec;

const WasteSpec *waste_get_spec(wasteType type);