#include "sdkconfig.h"

#if CONFIG_DASHBOARD_CAN_LOOPBACK

#include "fake_ecu.h"
#include "vehicle_state.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "fake_ecu";

void fake_ecu_task(void *arg)
{
    ESP_LOGW(TAG, "Fake ECU started — writing directly to vehicle_state");

    uint16_t rpm = 800;
    bool rpm_up = true;
    int16_t coolant = 50;
    bool coolant_up = true;
    uint8_t throttle = 0;
    bool throttle_up = true;

    while (1) {
        /* Sweep RPM 800-9000 */
        if (rpm_up) { rpm += 200; if (rpm >= 9000) rpm_up = false; }
        else { rpm -= 200; if (rpm <= 800) rpm_up = true; }

        /* Sweep coolant 50-130C (all color zones) */
        if (coolant_up) { coolant += 2; if (coolant >= 130) coolant_up = false; }
        else { coolant -= 2; if (coolant <= 50) coolant_up = true; }

        /* Sweep throttle 0-100% */
        if (throttle_up) { throttle += 5; if (throttle >= 100) throttle_up = false; }
        else { throttle -= 5; if (throttle == 0) throttle_up = true; }

        if (xSemaphoreTake(g_vehicle_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            g_vehicle_state.rpm = rpm;
            g_vehicle_state.speed_kmh = 65;
            g_vehicle_state.coolant_temp = coolant;
            g_vehicle_state.intake_temp = 35;
            g_vehicle_state.battery_volt = 12.8f;
            g_vehicle_state.throttle_pct = throttle;
            g_vehicle_state.engine_load = 42;
            g_vehicle_state.map_kpa = 40 + (throttle * 60 / 100);
            g_vehicle_state.timing_advance = 10.0f + (float)rpm / 500.0f;
            g_vehicle_state.fuel_trim_short = -2.5f + (float)(throttle % 20) * 0.5f;
            g_vehicle_state.baro_kpa = 101;
            g_vehicle_state.ecu_connected = true;
            xSemaphoreGive(g_vehicle_mutex);
        }

        /* ~100ms per update → RPM sweeps at ~2 Hz feel */
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

#endif /* CONFIG_DASHBOARD_CAN_LOOPBACK */
