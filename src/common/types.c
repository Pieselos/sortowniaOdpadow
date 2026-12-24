#include "types.h"
#include <stddef.h>

static const WasteSpec WASTE_SPECS[WASTE_TYPE_COUNT] = {
    [WASTE_A]  = { "A",  1, 5,  100, false },
    [WASTE_B]  = { "B",  2, 4,  200, false },
    [WASTE_C]  = { "C",  3, 3,  300, false },
    [WASTE_D]  = { "D",  4, 2,  200, false },
    [WASTE_E]  = { "E",  5, 1,  100, false },
    [WASTE_F1] = { "F1", 6, 1, -150, true  },
    [WASTE_F2] = { "F2", 1, 6, -250, true  }
};

const WasteSpec *waste_get_spec(wasteType type) {
    if (type < 0 || type >= WASTE_TYPE_COUNT) {
        return NULL;
    }
    return &WASTE_SPECS[type];
}

