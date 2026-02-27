#pragma once

#include "lvgl.h"

void ui_gauge_create(lv_obj_t *parent);
void ui_gauge_set_rpm(uint16_t rpm);
void ui_gauge_set_speed(uint8_t speed);
