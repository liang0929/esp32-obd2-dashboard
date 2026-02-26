#pragma once

#include "lvgl.h"
#include "vehicle_state.h"

void ui_panels_create(lv_obj_t *parent);
void ui_panels_update(const vehicle_state_t *state);
