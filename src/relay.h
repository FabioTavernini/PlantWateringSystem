#pragma once
#include <stdbool.h>
#include "config.h"

void relay_init(void);
void relay_set(int idx, bool on);
bool relay_get(int idx);
