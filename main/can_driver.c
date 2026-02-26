#include "can_driver.h"
#include "board_config.h"
#include "esp_log.h"

static const char *TAG = "can_drv";

bool can_init(void)
{
#if CONFIG_DASHBOARD_CAN_LOOPBACK
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(PIN_CAN_TX, PIN_CAN_RX, TWAI_MODE_NO_ACK);
    ESP_LOGW(TAG, "CAN loopback test mode enabled");
#else
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(PIN_CAN_TX, PIN_CAN_RX, TWAI_MODE_NORMAL);
#endif
    g_config.rx_queue_len = 16;
    g_config.tx_queue_len = 5;

    twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    esp_err_t err = twai_driver_install(&g_config, &t_config, &f_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "TWAI install failed: %s", esp_err_to_name(err));
        return false;
    }

    err = twai_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "TWAI start failed: %s", esp_err_to_name(err));
        return false;
    }

    ESP_LOGI(TAG, "TWAI initialized (500kbps)");
    return true;
}

bool can_send(uint32_t id, const uint8_t *data, uint8_t len)
{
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
        ESP_LOGW(TAG, "TX failed: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

bool can_receive(twai_message_t *msg, uint32_t timeout_ms)
{
    return twai_receive(msg, pdMS_TO_TICKS(timeout_ms)) == ESP_OK;
}
