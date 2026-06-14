#pragma once
#include "config.h"

#define PLANT_COUNT    VALVE_COUNT
#define PLANT_NAME_MAX 32

void        plants_init(void);
const char* plants_get_name(int idx);
void        plants_set_name(int idx, const char* name);
