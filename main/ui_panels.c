#include "ui_panels.h"
#include "ui_gauge.h"
#include "board_config.h"

#define COLOR_AMBER     lv_color_make(0xFF, 0xC0, 0x00)
#define COLOR_GREY      lv_color_make(0x66, 0x66, 0x66)

#define NUM_PAGES 3

static lv_obj_t *pages[NUM_PAGES];
static lv_obj_t *dots[NUM_PAGES];
static int current_page = 0;

/* Swipe detection state */
static lv_coord_t swipe_start_x = 0;
static bool swiping = false;

static void show_page(int idx)
{
    if (idx < 0 || idx >= NUM_PAGES) return;
    current_page = idx;
    for (int i = 0; i < NUM_PAGES; i++) {
        if (i == idx)
            lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
    }
    /* Update dots */
    for (int i = 0; i < NUM_PAGES; i++) {
        lv_obj_set_style_bg_color(dots[i],
            (i == idx) ? lv_color_white() : COLOR_GREY, 0);
    }
}

static void swipe_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_get_act();
    if (!indev) return;

    lv_point_t point;
    lv_indev_get_point(indev, &point);

    if (code == LV_EVENT_PRESSED) {
        swipe_start_x = point.x;
        swiping = true;
    } else if (code == LV_EVENT_RELEASED && swiping) {
        swiping = false;
        lv_coord_t dx = point.x - swipe_start_x;
        if (dx < -60 && current_page < NUM_PAGES - 1) {
            show_page(current_page + 1);
        } else if (dx > 60 && current_page > 0) {
            show_page(current_page - 1);
        }
    }
}

void ui_tabview_create(void)
{
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    /* Create 3 full-screen pages */
    for (int i = 0; i < NUM_PAGES; i++) {
        pages[i] = lv_obj_create(scr);
        lv_obj_remove_style_all(pages[i]);
        lv_obj_set_size(pages[i], LCD_H_RES, LCD_V_RES - 20);
        lv_obj_set_pos(pages[i], 0, 0);
        lv_obj_set_style_bg_color(pages[i], lv_color_black(), 0);
        lv_obj_set_style_bg_opa(pages[i], LV_OPA_COVER, 0);
        lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_SCROLLABLE);
        /* Swipe events on each page */
        lv_obj_add_flag(pages[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(pages[i], swipe_event_cb, LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(pages[i], swipe_event_cb, LV_EVENT_RELEASED, NULL);
    }

    /* Create page content */
    ui_page_street_create(pages[0]);
    ui_page_track_create(pages[1]);
    ui_page_info_create(pages[2]);

    /* Page indicator dots at bottom */
    lv_coord_t dot_y = LCD_V_RES - 16;
    lv_coord_t dot_start_x = (LCD_H_RES - (NUM_PAGES * 10 + (NUM_PAGES - 1) * 14)) / 2;
    for (int i = 0; i < NUM_PAGES; i++) {
        dots[i] = lv_obj_create(scr);
        lv_obj_remove_style_all(dots[i]);
        lv_obj_set_size(dots[i], 10, 10);
        lv_obj_set_pos(dots[i], dot_start_x + i * 24, dot_y);
        lv_obj_set_style_radius(dots[i], 5, 0);
        lv_obj_set_style_bg_opa(dots[i], LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(dots[i],
            (i == 0) ? lv_color_white() : COLOR_GREY, 0);
        lv_obj_clear_flag(dots[i], LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    }

    show_page(0);
}

void ui_tabview_update(const vehicle_state_t *state)
{
    /* Only update the visible page for performance */
    switch (current_page) {
    case 0: ui_page_street_update(state); break;
    case 1: ui_page_track_update(state); break;
    case 2: ui_page_info_update(state); break;
    }
}
