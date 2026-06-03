#pragma once
#include <stdbool.h>

typedef struct {
    bool active;
    int  plant_idx;
    int  duration_s;
    int  remaining_s;
} WateringStatus;

void          watering_init(void);
bool          watering_start(int plant_idx, int duration_s);
void          watering_stop(void);
WateringStatus watering_get_status(void);
