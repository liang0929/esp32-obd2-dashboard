#include "hal_lcd.h"
#include "board_config.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"

static const char *TAG = "hal_lcd";
static esp_lcd_panel_handle_t panel_handle = NULL;

void lcd_init(void)
{
    ESP_LOGI(TAG, "Initializing RGB LCD");

    esp_lcd_rgb_panel_config_t panel_config = {
        .clk_src = LCD_CLK_SRC_PLL160M,
        .timings = {
            .pclk_hz = LCD_PIXEL_CLOCK_HZ,
            .h_res = LCD_H_RES,
            .v_res = LCD_V_RES,
            .hsync_pulse_width = 4,
            .hsync_back_porch = 8,
            .hsync_front_porch = 8,
            .vsync_pulse_width = 4,
            .vsync_back_porch = 8,
            .vsync_front_porch = 8,
            .flags = {
                .hsync_idle_low = true,
                .vsync_idle_low = true,
                .pclk_active_neg = true,
            },
        },
        .data_width = 16,
        .sram_trans_align = 8,
        .psram_trans_align = 64,
        .hsync_gpio_num = PIN_HSYNC,
        .vsync_gpio_num = PIN_VSYNC,
        .de_gpio_num = PIN_DE,
        .pclk_gpio_num = PIN_PCLK,
        .disp_gpio_num = -1,
        .data_gpio_nums = {
            PIN_D0, PIN_D1, PIN_D2, PIN_D3, PIN_D4,
            PIN_D5, PIN_D6, PIN_D7, PIN_D8, PIN_D9,
            PIN_D10, PIN_D11, PIN_D12, PIN_D13, PIN_D14, PIN_D15,
        },
        .flags.fb_in_psram = true,
        .bounce_buffer_size_px = LCD_H_RES * 10,
    };

    ESP_ERROR_CHECK(esp_lcd_new_rgb_panel(&panel_config, &panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
}

esp_lcd_panel_handle_t lcd_get_panel(void)
{
    return panel_handle;
}
