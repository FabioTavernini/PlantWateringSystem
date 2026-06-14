#include "relay.h"
#include "config.h"
#include "driver/gpio.h"
#include <stdbool.h>

static const gpio_num_t PINS[] = RELAY_GPIO_PINS;
#define RELAY_COUNT ((int)(sizeof(PINS) / sizeof(PINS[0])))
static bool s_state[sizeof(PINS) / sizeof(PINS[0])] = {false};

void relay_init(void) {
    for (int i = 0; i < RELAY_COUNT; i++) {
        gpio_reset_pin(PINS[i]);
        gpio_set_direction(PINS[i], GPIO_MODE_OUTPUT);
        gpio_set_level(PINS[i], 1); /* active-low relay board: HIGH = off */
        s_state[i] = false;
    }
}

void relay_set(int idx, bool on) {
    if (idx < 0 || idx >= RELAY_COUNT) return;
    s_state[idx] = on;
    gpio_set_level(PINS[idx], on ? 0 : 1);
}

bool relay_get(int idx) {
    if (idx < 0 || idx >= RELAY_COUNT) return false;
    return s_state[idx];
}
