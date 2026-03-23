#include "can_driver.h"
#include "board_config.h"
#include "esp_log.h"
#include <inttypes.h>

static const char *TAG = "can_drv";
static bool driver_installed = false;

bool can_init(void)
{
    return can_init_bitrate(500);
}

static bool can_init_mode(uint32_t bitrate_kbps, twai_mode_t mode)
{
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(PIN_CAN_TX, PIN_CAN_RX, mode);
    g_config.rx_queue_len = 64;
    g_config.tx_queue_len = 5;

    twai_timing_config_t t_config;
    switch (bitrate_kbps) {
    case 125:  t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_125KBITS();  break;
    case 250:  t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_250KBITS();  break;
    case 500:  t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_500KBITS();  break;
    case 1000: t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_1MBITS();    break;
    default:   t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_500KBITS();  break;
    }

    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    esp_err_t err = twai_driver_install(&g_config, &t_config, &f_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "TWAI install failed: %s", esp_err_to_name(err));
        return false;
    }

    err = twai_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "TWAI start failed: %s", esp_err_to_name(err));
        twai_driver_uninstall();
        return false;
    }

    driver_installed = true;
    const char *mode_str = (mode == TWAI_MODE_LISTEN_ONLY) ? "LISTEN_ONLY" :
                           (mode == TWAI_MODE_NO_ACK) ? "NO_ACK" : "NORMAL";
    ESP_LOGI(TAG, "TWAI initialized (%"PRIu32" kbps, %s)", bitrate_kbps, mode_str);
    return true;
}

bool can_init_bitrate(uint32_t bitrate_kbps)
{
    return can_init_mode(bitrate_kbps, TWAI_MODE_NORMAL);
}

bool can_init_listen_only(uint32_t bitrate_kbps)
{
    return can_init_mode(bitrate_kbps, TWAI_MODE_LISTEN_ONLY);
}

void can_deinit(void)
{
    if (driver_installed) {
        twai_stop();
        twai_driver_uninstall();
        driver_installed = false;
    }
}

bool can_send(uint32_t id, const uint8_t *data, uint8_t len)
{
    /* Recover from bus-off state automatically */
    static uint32_t last_busoff_log = 0;
    twai_status_info_t status;
    if (twai_get_status_info(&status) == ESP_OK) {
        if (status.state == TWAI_STATE_BUS_OFF) {
            uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;
            if (now - last_busoff_log > 10000) {
                ESP_LOGW(TAG, "Bus-off (no ACK on bus), recovering... tx_err=%"PRId32" rx_err=%"PRId32,
                         status.tx_error_counter, status.rx_error_counter);
                last_busoff_log = now;
            }
            twai_initiate_recovery();
            vTaskDelay(pdMS_TO_TICKS(200));
            twai_start();
            return false;
        }
        if (status.state == TWAI_STATE_STOPPED) {
            twai_start();
            return false;
        }
    }

    twai_message_t msg = {
        .identifier = id,
        .data_length_code = len,
        .extd = 0,
        .rtr = 0,
    };
    for (int i = 0; i < len && i < 8; i++) {
        msg.data[i] = data[i];
    }

    esp_err_t err = twai_transmit(&msg, pdMS_TO_TICKS(100));
    if (err != ESP_OK) {
        ESP_LOGD(TAG, "TX failed: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

bool can_receive(twai_message_t *msg, uint32_t timeout_ms)
{
    return twai_receive(msg, pdMS_TO_TICKS(timeout_ms)) == ESP_OK;
}
