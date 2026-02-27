#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "lvgl.h"

#include "board_config.h"
#include "hal_lcd.h"
#include "hal_touch.h"
#include "vehicle_state.h"
#include "obd2.h"
#include "ui_gauge.h"
#include "ui_panels.h"
#include "fake_ecu.h"

#define TAG "dashboard"

/* Global vehicle state */
vehicle_state_t g_vehicle_state;
SemaphoreHandle_t g_vehicle_mutex;

static lv_disp_draw_buf_t disp_buf;
static lv_disp_drv_t disp_drv;

/* ---- LVGL callbacks ---- */
static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map)
{
    esp_lcd_panel_draw_bitmap(lcd_get_panel(), area->x1, area->y1,
                              area->x2 + 1, area->y2 + 1, color_map);
    lv_disp_flush_ready(drv);
}

static void lvgl_touch_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    uint16_t x[1], y[1];
    uint16_t strength[1];
    uint8_t count = 0;

    esp_lcd_touch_read_data(touch_get_handle());
    bool touched = esp_lcd_touch_get_coordinates(touch_get_handle(), x, y, strength, &count, 1);

    if (touched && count > 0) {
        data->point.x = x[0];
        data->point.y = y[0];
        data->state = LV_INDEV_STATE_PR;
    } else {
        data->state = LV_INDEV_STATE_REL;
    }
}

static void lvgl_tick_cb(void *arg)
{
    lv_tick_inc(LVGL_TICK_MS);
}

/* ---- LVGL init ---- */
static void lvgl_init(void)
{
    lv_init();

    void *buf1 = heap_caps_malloc(LCD_H_RES * LVGL_BUF_LINES * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    void *buf2 = heap_caps_malloc(LCD_H_RES * LVGL_BUF_LINES * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    assert(buf1 && buf2);
    lv_disp_draw_buf_init(&disp_buf, buf1, buf2, LCD_H_RES * LVGL_BUF_LINES);

    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = LCD_H_RES;
    disp_drv.ver_res = LCD_V_RES;
    disp_drv.flush_cb = lvgl_flush_cb;
    disp_drv.draw_buf = &disp_buf;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = lvgl_touch_cb;
    lv_indev_drv_register(&indev_drv);

    const esp_timer_create_args_t tick_args = {
        .callback = lvgl_tick_cb,
        .name = "lvgl_tick",
    };
    esp_timer_handle_t tick_timer;
    ESP_ERROR_CHECK(esp_timer_create(&tick_args, &tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tick_timer, LVGL_TICK_MS * 1000));
}

/* ---- UI update timer (called from LVGL timer context on Core 1) ---- */
static void ui_update_timer_cb(lv_timer_t *timer)
{
    vehicle_state_t local_state;

    if (xSemaphoreTake(g_vehicle_mutex, pdMS_TO_TICKS(5)) == pdTRUE) {
        local_state = g_vehicle_state;
        xSemaphoreGive(g_vehicle_mutex);
    } else {
        return; /* skip this frame, use last known values */
    }

    ui_gauge_set_rpm(local_state.rpm);
    ui_gauge_set_speed(local_state.speed_kmh);
    ui_panels_update(&local_state);
}

/* ---- Create dashboard UI ---- */
static void create_ui(void)
{
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    ui_gauge_create(scr);
    ui_panels_create(scr);

    /* Periodic UI update from vehicle state */
    lv_timer_create(ui_update_timer_cb, 16, NULL);
}

/* ---- Main (runs on Core 1) ---- */
void app_main(void)
{
    ESP_LOGI(TAG, "Init vehicle state");
    vehicle_state_init();

    ESP_LOGI(TAG, "Init LCD");
    lcd_init();

    ESP_LOGI(TAG, "Init Touch");
    touch_init();

    ESP_LOGI(TAG, "Init LVGL");
    lvgl_init();

    ESP_LOGI(TAG, "Create UI");
    create_ui();

#if CONFIG_DASHBOARD_CAN_LOOPBACK
    ESP_LOGW(TAG, "Starting fake ECU task (test mode, CAN disabled)");
    xTaskCreatePinnedToCore(fake_ecu_task, "fake_ecu", 4096, NULL, 4, NULL, 0);
#else
    /* Start CAN/OBD2 task on Core 0 */
    ESP_LOGI(TAG, "Starting CAN/OBD2 task on Core 0");
    xTaskCreatePinnedToCore(can_obd2_task, "can_obd2", 8192, NULL, 5, NULL, 0);
#endif

    /* LVGL main loop on Core 1 */
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10));
        lv_timer_handler();
    }
}
