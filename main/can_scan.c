#include "can_scan.h"
#include "can_driver.h"
#include "board_config.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <inttypes.h>

static const char *TAG = "can_scan";

/* Log GPIO 19 (CAN RX) and GPIO 20 (CAN TX) logic levels */
static void log_can_gpio(const char *context)
{
    int rx = gpio_get_level(PIN_CAN_RX);
    int tx = gpio_get_level(PIN_CAN_TX);
    ESP_LOGW(TAG, "[GPIO] %s — RX(GPIO%d)=%d  TX(GPIO%d)=%d",
             context, PIN_CAN_RX, rx, PIN_CAN_TX, tx);
}

/* Bitrates to try */
static const uint32_t bitrates[] = {500, 250, 125, 1000};
#define NUM_BITRATES (sizeof(bitrates) / sizeof(bitrates[0]))

/* OBD2 request IDs to try */
static const uint32_t request_ids[] = {
    0x7DF,  /* Standard OBD2 broadcast */
    0x7E0,  /* ECU #1 direct */
    0x7E1,  /* ECU #2 direct */
    0x7E2, 0x7E3, 0x7E4, 0x7E5, 0x7E6, 0x7E7,
};
#define NUM_REQ_IDS (sizeof(request_ids) / sizeof(request_ids[0]))

/* Try to send OBD2 PID 0x00 request and wait for any response */
static bool try_request(uint32_t req_id, uint32_t resp_timeout_ms)
{
    uint8_t data[8] = {0x02, 0x01, 0x00, 0x55, 0x55, 0x55, 0x55, 0x55};

    if (!can_send(req_id, data, 8)) {
        return false;
    }

    /* Wait for any response */
    twai_message_t msg;
    if (can_receive(&msg, resp_timeout_ms)) {
        ESP_LOGW(TAG, ">>> RESPONSE! req_id=0x%03"PRIX32" resp_id=0x%03"PRIX32
                 " DLC=%d data=[%02X %02X %02X %02X %02X %02X %02X %02X]",
                 req_id, msg.identifier, msg.data_length_code,
                 msg.data[0], msg.data[1], msg.data[2], msg.data[3],
                 msg.data[4], msg.data[5], msg.data[6], msg.data[7]);
        return true;
    }
    return false;
}

/* Phase 1: Passive listen - just listen for any CAN traffic on the bus */
static bool passive_listen(uint32_t bitrate, uint32_t duration_ms)
{
    ESP_LOGI(TAG, "--- Passive listen at %"PRIu32" kbps for %"PRIu32" ms ---", bitrate, duration_ms);

    can_deinit();
    if (!can_init_bitrate(bitrate)) {
        return false;
    }

    log_can_gpio("after TWAI init");

    uint32_t start = xTaskGetTickCount();
    uint32_t timeout_ticks = pdMS_TO_TICKS(duration_ms);
    int count = 0;

    uint32_t last_gpio_log = 0;
    while ((xTaskGetTickCount() - start) < timeout_ticks) {
        uint32_t now = xTaskGetTickCount();
        if ((now - last_gpio_log) >= pdMS_TO_TICKS(1000)) {
            log_can_gpio("passive listen");
            last_gpio_log = now;
        }
        twai_message_t msg;
        if (can_receive(&msg, 200)) {
            ESP_LOGW(TAG, ">>> TRAFFIC at %"PRIu32" kbps! id=0x%03"PRIX32
                     " DLC=%d data=[%02X %02X %02X %02X %02X %02X %02X %02X]",
                     bitrate, msg.identifier, msg.data_length_code,
                     msg.data[0], msg.data[1], msg.data[2], msg.data[3],
                     msg.data[4], msg.data[5], msg.data[6], msg.data[7]);
            count++;
            if (count >= 10) break;  /* enough samples */
        }
    }

    if (count > 0) {
        ESP_LOGW(TAG, "=== Found %d frames at %"PRIu32" kbps ===", count, bitrate);
        return true;
    }

    /* Check error counters to detect wrong bitrate */
    twai_status_info_t status;
    if (twai_get_status_info(&status) == ESP_OK) {
        ESP_LOGI(TAG, "  rx_err=%"PRId32" tx_err=%"PRId32" state=%d",
                 status.rx_error_counter, status.tx_error_counter, status.state);
    }

    return false;
}

void can_scan_task(void *arg)
{
    ESP_LOGW(TAG, "========================================");
    ESP_LOGW(TAG, "  CAN BUS SCANNER STARTED");
    ESP_LOGW(TAG, "  Make sure ignition is ON");
    ESP_LOGW(TAG, "========================================");

    vTaskDelay(pdMS_TO_TICKS(1000));

    log_can_gpio("before TWAI init");

    /* ---- Phase 1: Passive listen at each bitrate ---- */
    ESP_LOGW(TAG, "");
    ESP_LOGW(TAG, "== Phase 1: Passive listen (no transmit) ==");
    ESP_LOGW(TAG, "Listening for any CAN traffic from ECU...");

    uint32_t found_bitrate = 0;

    for (int b = 0; b < NUM_BITRATES; b++) {
        if (passive_listen(bitrates[b], 3000)) {
            found_bitrate = bitrates[b];
            ESP_LOGW(TAG, "*** CAN traffic detected at %"PRIu32" kbps! ***", found_bitrate);
            break;
        }
    }

    if (found_bitrate == 0) {
        ESP_LOGE(TAG, "");
        ESP_LOGE(TAG, "!! No CAN traffic detected at any bitrate !!");
        ESP_LOGE(TAG, "Possible causes:");
        ESP_LOGE(TAG, "  1. Ignition is OFF");
        ESP_LOGE(TAG, "  2. CAN H/L wiring is wrong");
        ESP_LOGE(TAG, "  3. This port is not CAN (maybe K-Line?)");
        ESP_LOGE(TAG, "  4. ECU does not broadcast on CAN");
        ESP_LOGE(TAG, "");
        ESP_LOGE(TAG, "Proceeding to Phase 2 anyway (active scan)...");
    }

    /* ---- Phase 2: Active scan - try sending OBD2 requests ---- */
    ESP_LOGW(TAG, "");
    ESP_LOGW(TAG, "== Phase 2: Active OBD2 scan ==");

    for (int b = 0; b < NUM_BITRATES; b++) {
        uint32_t bitrate = found_bitrate ? found_bitrate : bitrates[b];

        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "--- Trying %"PRIu32" kbps ---", bitrate);

        can_deinit();
        if (!can_init_bitrate(bitrate)) {
            continue;
        }

        vTaskDelay(pdMS_TO_TICKS(200));

        for (int i = 0; i < NUM_REQ_IDS; i++) {
            log_can_gpio("before send");
            ESP_LOGI(TAG, "  Sending PID 0x00 to 0x%03"PRIX32"...", request_ids[i]);

            if (try_request(request_ids[i], 1000)) {
                ESP_LOGW(TAG, "");
                ESP_LOGW(TAG, "========================================");
                ESP_LOGW(TAG, "  SUCCESS!");
                ESP_LOGW(TAG, "  Bitrate: %"PRIu32" kbps", bitrate);
                ESP_LOGW(TAG, "  Request ID: 0x%03"PRIX32, request_ids[i]);
                ESP_LOGW(TAG, "========================================");

                /* Try more PIDs on this ID */
                ESP_LOGI(TAG, "Testing individual PIDs...");
                uint8_t test_pids[] = {0x0C, 0x0D, 0x05, 0x0F, 0x11, 0x04, 0x42};
                const char *pid_names[] = {"RPM", "Speed", "Coolant", "IntakeTemp", "Throttle", "Load", "Battery"};
                for (int p = 0; p < 7; p++) {
                    uint8_t req_data[8] = {0x02, 0x01, test_pids[p], 0x55, 0x55, 0x55, 0x55, 0x55};
                    can_send(request_ids[i], req_data, 8);
                    twai_message_t resp;
                    if (can_receive(&resp, 500)) {
                        ESP_LOGW(TAG, "  PID 0x%02X (%s): [%02X %02X %02X %02X %02X %02X %02X %02X]",
                                 test_pids[p], pid_names[p],
                                 resp.data[0], resp.data[1], resp.data[2], resp.data[3],
                                 resp.data[4], resp.data[5], resp.data[6], resp.data[7]);
                    } else {
                        ESP_LOGI(TAG, "  PID 0x%02X (%s): no response", test_pids[p], pid_names[p]);
                    }
                    vTaskDelay(pdMS_TO_TICKS(100));
                }

                /* Done */
                ESP_LOGW(TAG, "");
                ESP_LOGW(TAG, "Scan complete. Use these settings in your config.");
                vTaskDelete(NULL);
                return;
            }

            /* Small delay between attempts, check bus health */
            twai_status_info_t status;
            if (twai_get_status_info(&status) == ESP_OK) {
                if (status.state == TWAI_STATE_BUS_OFF) {
                    log_can_gpio("bus-off detected");
                    ESP_LOGW(TAG, "  Bus-off at %"PRIu32" kbps, skipping remaining IDs", bitrate);
                    twai_initiate_recovery();
                    vTaskDelay(pdMS_TO_TICKS(300));
                    twai_start();
                    break;  /* try next bitrate */
                }
            }
            vTaskDelay(pdMS_TO_TICKS(50));
        }

        /* If we already found the bitrate from passive listen, don't try others */
        if (found_bitrate) break;
    }

    ESP_LOGE(TAG, "");
    ESP_LOGE(TAG, "========================================");
    ESP_LOGE(TAG, "  SCAN COMPLETE - NO ECU RESPONSE");
    ESP_LOGE(TAG, "  Check wiring and connections");
    ESP_LOGE(TAG, "========================================");

    can_deinit();
    vTaskDelete(NULL);
}
