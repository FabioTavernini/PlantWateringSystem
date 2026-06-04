#pragma once
#include <stdbool.h>

/* Valve relays: indices 0..VALVE_COUNT-1
   Pump relay:   index PUMP_RELAY_IDX
   GPIOs start at RELAY_BASE_GPIO (see config.h) */
#define VALVE_COUNT    3
#define PUMP_RELAY_IDX 0
#define VALVE_BASE_IDX 1   /* relay index of the first valve */
#define RELAY_COUNT    4

void relay_init(void);
void relay_set(int idx, bool on);
bool relay_get(int idx);
