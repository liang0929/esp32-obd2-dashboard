#pragma once

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

typedef struct {
    uint16_t rpm;           /* 0-10000 */
    uint8_t  speed_kmh;     /* 0-255 km/h */
    int16_t  coolant_temp;  /* -40 to 215 C */
    int16_t  intake_temp;   /* -40 to 215 C */
    float    battery_volt;  /* 0-20 V */
    uint8_t  throttle_pct;  /* 0-100 % */
    uint8_t  engine_load;   /* 0-100 % (DRG ECU always returns 0) */
    uint8_t  map_kpa;       /* 0-255 kPa intake manifold pressure */
    float    timing_advance; /* degrees BTDC: A/2 - 64 */
    float    fuel_trim_short; /* %: (A-128)*100/128 */
    uint8_t  baro_kpa;      /* 0-255 kPa barometric pressure */
    bool     ecu_connected;
} vehicle_state_t;

extern vehicle_state_t g_vehicle_state;
extern SemaphoreHandle_t g_vehicle_mutex;

static inline void vehicle_state_init(void)
{
    g_vehicle_mutex = xSemaphoreCreateMutex();
    assert(g_vehicle_mutex != NULL);
    g_vehicle_state = (vehicle_state_t){
        .rpm = 0,
        .speed_kmh = 0,
        .coolant_temp = -40,
        .intake_temp = -40,
        .battery_volt = 0.0f,
        .throttle_pct = 0,
        .engine_load = 0,
        .map_kpa = 0,
        .timing_advance = 0.0f,
        .fuel_trim_short = 0.0f,
        .baro_kpa = 0,
        .ecu_connected = false,
    };
}
