#pragma once

#include "lvgl.h"
#include "vehicle_state.h"

/* Page 1: Street — RPM arc + speed + coolant + battery + ECU status */
void ui_page_street_create(lv_obj_t *parent);
void ui_page_street_update(const vehicle_state_t *state);

/* Page 2: Track — RPM arc + speed + throttle bar + MAP bar + coolant */
void ui_page_track_create(lv_obj_t *parent);
void ui_page_track_update(const vehicle_state_t *state);

/* Page 3: Info — all parameters as text list */
void ui_page_info_create(lv_obj_t *parent);
void ui_page_info_update(const vehicle_state_t *state);
