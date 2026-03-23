#pragma once

#include "esp_lcd_touch.h"

void i2c_bus_init(void);
void touch_init(void);
esp_lcd_touch_handle_t touch_get_handle(void);
