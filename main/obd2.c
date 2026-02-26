#include "obd2.h"
#include "can_driver.h"
#include "vehicle_state.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "obd2";

static uint32_t supported_pids = 0;
static int fail_count = 0;
#define MAX_FAIL_COUNT 5

/* Priority polling: RPM gets 2x frequency */
static const uint8_t poll_sequence[] = {
    OBD2_PID_RPM, OBD2_PID_RPM, OBD2_PID_SPEED,
    OBD2_PID_RPM, OBD2_PID_RPM, OBD2_PID_THROTTLE,
    OBD2_PID_RPM, OBD2_PID_RPM, OBD2_PID_COOLANT_TEMP,
    OBD2_PID_RPM, OBD2_PID_RPM, OBD2_PID_ENGINE_LOAD,
    OBD2_PID_RPM, OBD2_PID_RPM, OBD2_PID_BATTERY_VOLTAGE,
    OBD2_PID_RPM, OBD2_PID_RPM, OBD2_PID_INTAKE_TEMP,
};
#define POLL_SEQ_LEN (sizeof(poll_sequence) / sizeof(poll_sequence[0]))

void obd2_request_pid(uint8_t pid)
{
    uint8_t data[8] = {0x02, 0x01, pid, 0x00, 0x00, 0x00, 0x00, 0x00};
    can_send(OBD2_REQUEST_ID, data, 8);
}

void obd2_scan_supported_pids(void)
{
    ESP_LOGI(TAG, "Scanning supported PIDs...");
    obd2_request_pid(OBD2_PID_SUPPORTED_01_20);

    twai_message_t msg;
    if (can_receive(&msg, 1000)) {
        if (msg.identifier == OBD2_RESPONSE_ID && msg.data_length_code >= 7 &&
            msg.data[1] == 0x41 && msg.data[2] == 0x00) {
            supported_pids = ((uint32_t)msg.data[3] << 24) |
                             ((uint32_t)msg.data[4] << 16) |
                             ((uint32_t)msg.data[5] << 8)  |
                             (uint32_t)msg.data[6];
            ESP_LOGI(TAG, "Supported PIDs bitmask: 0x%08lX", (unsigned long)supported_pids);
        }
    } else {
        ESP_LOGW(TAG, "No response to PID scan");
    }
}

void obd2_process_response(const uint8_t *data, uint8_t len)
{
    if (len < 4 || data[1] != 0x41) return;

    uint8_t pid = data[2];
    uint8_t a = data[3];
    uint8_t b = (len > 4) ? data[4] : 0;

    if (xSemaphoreTake(g_vehicle_mutex, pdMS_TO_TICKS(10)) != pdTRUE) return;

    switch (pid) {
    case OBD2_PID_RPM:
        g_vehicle_state.rpm = (uint16_t)(((uint16_t)a * 256 + b) / 4);
        break;
    case OBD2_PID_SPEED:
        g_vehicle_state.speed_kmh = a;
        break;
    case OBD2_PID_COOLANT_TEMP:
        g_vehicle_state.coolant_temp = (int16_t)(a - 40);
        break;
    case OBD2_PID_INTAKE_TEMP:
        g_vehicle_state.intake_temp = (int16_t)(a - 40);
        break;
    case OBD2_PID_BATTERY_VOLTAGE:
        g_vehicle_state.battery_volt = (float)(a * 256 + b) / 1000.0f;
        break;
    case OBD2_PID_THROTTLE:
        g_vehicle_state.throttle_pct = (uint8_t)(a * 100 / 255);
        break;
    case OBD2_PID_ENGINE_LOAD:
        g_vehicle_state.engine_load = (uint8_t)(a * 100 / 255);
        break;
    }

    g_vehicle_state.ecu_connected = true;
    xSemaphoreGive(g_vehicle_mutex);

    fail_count = 0;
}

void can_obd2_task(void *arg)
{
    ESP_LOGI(TAG, "CAN/OBD2 task started on core %d", xPortGetCoreID());

    if (!can_init()) {
        ESP_LOGE(TAG, "CAN init failed, task exiting");
        vTaskDelete(NULL);
        return;
    }

    vTaskDelay(pdMS_TO_TICKS(500));
    obd2_scan_supported_pids();

    int seq_idx = 0;

    while (1) {
        /* If ECU disconnected, retry slowly */
        if (fail_count >= MAX_FAIL_COUNT) {
            if (xSemaphoreTake(g_vehicle_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                g_vehicle_state.ecu_connected = false;
                xSemaphoreGive(g_vehicle_mutex);
            }
            vTaskDelay(pdMS_TO_TICKS(2000));
            fail_count = MAX_FAIL_COUNT; /* keep at max, reset on success */
        }

        uint8_t pid = poll_sequence[seq_idx];
        obd2_request_pid(pid);

        twai_message_t msg;
        if (can_receive(&msg, 500)) {
            if (msg.identifier == OBD2_RESPONSE_ID) {
                obd2_process_response(msg.data, msg.data_length_code);
            }
        } else {
            fail_count++;
            ESP_LOGD(TAG, "PID 0x%02X timeout (fail=%d)", pid, fail_count);
        }

        seq_idx = (seq_idx + 1) % POLL_SEQ_LEN;

        /* Small delay between requests to avoid flooding ECU */
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
