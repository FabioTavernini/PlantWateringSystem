#pragma once
#include <stdbool.h>
#include <stdint.h>

#define MAX_SCHEDULES 20

/* days bitmask: bit0=Sun, bit1=Mon, ..., bit6=Sat (matches tm_wday) */
typedef struct {
    int     id;
    int     plant_idx;
    int     duration_s;
    uint8_t days;
    uint8_t hour;
    uint8_t minute;
    bool    enabled;
} Schedule;

void scheduler_init(void);
int  scheduler_add(int plant_idx, int duration_s, uint8_t days, uint8_t hour, uint8_t minute);
bool scheduler_remove(int id);
int  scheduler_get_all(Schedule* out, int max_count);
