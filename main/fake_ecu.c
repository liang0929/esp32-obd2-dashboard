#include "sdkconfig.h"

#if CONFIG_DASHBOARD_CAN_LOOPBACK

#include "fake_ecu.h"
#include "obd2.h"
#include "esp_log.h"
#include "driver/twai.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "fake_ecu";

static void send_response(uint8_t pid, uint8_t a, uint8_t b, uint8_t extra_bytes)
{
    uint8_t data[8] = {0};
    data[0] = 3 + (extra_bytes > 0 ? 1 : 0); /* byte count */
    data[1] = 0x41;
    data[2] = pid;
    data[3] = a;
    data[4] = b;

    twai_message_t msg = {
        .identifier = OBD2_RESPONSE_ID,
        .data_length_code = 8,
    };
    memcpy(msg.data, data, 8);
    twai_transmit(&msg, pdMS_TO_TICKS(100));
}

void fake_ecu_task(void *arg)
{
    ESP_LOGW(TAG, "Fake ECU started — loopback test mode");
    vTaskDelay(pdMS_TO_TICKS(3000));

    uint16_t rpm = 800;
    bool rpm_up = true;
    int16_t coolant = 50;
    bool coolant_up = true;
    uint8_t throttle = 0;
    bool throttle_up = true;
    int cycle = 0;

    while (1) {
        /* Wait for OBD2 request, then respond */
        twai_message_t req;
        if (twai_receive(&req, pdMS_TO_TICKS(1000)) != ESP_OK) {
            continue;
        }

        /* Only respond to OBD2 requests */
        if (req.identifier != OBD2_REQUEST_ID) continue;
        if (req.data[0] != 0x02 || req.data[1] != 0x01) continue;

        uint8_t pid = req.data[2];

        switch (pid) {
        case OBD2_PID_SUPPORTED_01_20:
            /* Report support for PIDs 04,05,0C,0D,0F,11,42 */
            send_response(0x00, 0x18, 0x3A, 1); /* bitmask: bits for 04,05,0C,0D,0F,11 */
            /* Note: PID 0x42 is outside 01-20 range, but we respond anyway */
            break;

        case OBD2_PID_RPM: {
            /* Sweep 800-9000 RPM */
            uint16_t raw = rpm * 4;
            send_response(pid, raw >> 8, raw & 0xFF, 1);
            if (rpm_up) { rpm += 200; if (rpm >= 9000) rpm_up = false; }
            else { rpm -= 200; if (rpm <= 800) rpm_up = true; }
            break;
        }

        case OBD2_PID_SPEED:
            /* Fixed 65 km/h */
            send_response(pid, 65, 0, 0);
            break;

        case OBD2_PID_COOLANT_TEMP:
            /* Sweep 50-130C to test all color zones */
            send_response(pid, (uint8_t)(coolant + 40), 0, 0);
            cycle++;
            if (cycle % 3 == 0) { /* slower sweep */
                if (coolant_up) { coolant += 2; if (coolant >= 130) coolant_up = false; }
                else { coolant -= 2; if (coolant <= 50) coolant_up = true; }
            }
            break;

        case OBD2_PID_INTAKE_TEMP:
            /* Fixed 35C */
            send_response(pid, 75, 0, 0);
            break;

        case OBD2_PID_BATTERY_VOLTAGE: {
            /* Fixed 12.8V = 12800 */
            uint16_t mv = 12800;
            send_response(pid, mv >> 8, mv & 0xFF, 1);
            break;
        }

        case OBD2_PID_THROTTLE:
            /* Sweep 0-100% */
            send_response(pid, (uint8_t)(throttle * 255 / 100), 0, 0);
            if (throttle_up) { throttle += 5; if (throttle >= 100) throttle_up = false; }
            else { throttle -= 5; if (throttle == 0) throttle_up = true; }
            break;

        case OBD2_PID_ENGINE_LOAD:
            /* Fixed 42% */
            send_response(pid, (uint8_t)(42 * 255 / 100), 0, 0);
            break;

        default:
            break;
        }
    }
}

#endif /* CONFIG_DASHBOARD_CAN_LOOPBACK */
