#pragma once

#include "lvgl.h"
#include "vehicle_state.h"

/* Top-level tabview with 3 pages + page indicator dots */
void ui_tabview_create(void);
void ui_tabview_update(const vehicle_state_t *state);
