#include "hal_touch.h"
#include "board_config.h"
#include "driver/i2c.h"
#include "esp_lcd_touch_gt911.h"
#include "esp_log.h"

static const char *TAG = "hal_touch";
static esp_lcd_touch_handle_t touch_handle = NULL;

void i2c_bus_init(void)
{
    i2c_config_t i2c_conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = PIN_I2C_SDA,
        .scl_io_num = PIN_I2C_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ_HZ,
    };
    ESP_ERROR_CHECK(i2c_param_config(I2C_PORT, &i2c_conf));
    ESP_ERROR_CHECK(i2c_driver_install(I2C_PORT, I2C_MODE_MASTER, 0, 0, 0));
    ESP_LOGI(TAG, "I2C bus initialized (SDA=%d, SCL=%d, %d Hz)", PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
}

void touch_init(void)
{
    ESP_LOGI(TAG, "Initializing GT911 touch");

    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_i2c_config_t io_config = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c((esp_lcd_i2c_bus_handle_t)I2C_PORT, &io_config, &io_handle));

    esp_lcd_touch_config_t touch_cfg = {
        .x_max = LCD_H_RES,
        .y_max = LCD_V_RES,
        .rst_gpio_num = -1,
        .int_gpio_num = -1,
    };
    esp_err_t ret = esp_lcd_touch_new_i2c_gt911(io_handle, &touch_cfg, &touch_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "GT911 init failed (0x%x), touch disabled", ret);
        touch_handle = NULL;
    }
}

esp_lcd_touch_handle_t touch_get_handle(void)
{
    return touch_handle;
}
