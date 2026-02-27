#include "ui_gauge.h"
#include "board_config.h"
#include <inttypes.h>

#define COLOR_RED       lv_color_make(0xE0, 0x00, 0x00)
#define COLOR_DARK_BG   lv_color_make(0x1A, 0x1A, 0x1A)
#define COLOR_LABEL_GRY lv_color_make(0x66, 0x66, 0x66)

static lv_obj_t *rpm_bar = NULL;
static lv_obj_t *rpm_label = NULL;
static lv_obj_t *speed_label = NULL;

static uint16_t current_rpm = 0;
static lv_anim_t rpm_anim;

/* helper: non-interactive decoration rectangle */
static lv_obj_t *decor_rect(lv_obj_t *parent, lv_coord_t x, lv_coord_t y,
                             lv_coord_t w, lv_coord_t h, lv_color_t color)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_style_bg_color(obj, color, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    return obj;
}

/* ---- RPM bar animation callback ---- */
static void anim_rpm_cb(void *obj, int32_t value)
{
    (void)obj;
    lv_bar_set_value(rpm_bar, value, LV_ANIM_OFF);

    char buf[8];
    lv_snprintf(buf, sizeof(buf), "%" PRId32, value);
    lv_label_set_text(rpm_label, buf);

    /* bar color by zone */
    lv_color_t c;
    if (value >= 7000)      c = COLOR_RED;
    else if (value >= 5500) c = lv_color_make(0xFF, 0xCC, 0x00);
    else                    c = lv_color_white();
    lv_obj_set_style_bg_color(rpm_bar, c, LV_PART_INDICATOR);

    current_rpm = (uint16_t)value;
}

void ui_gauge_create(lv_obj_t *parent)
{
    /* ===== Red accent — left edge strip ===== */
    decor_rect(parent, 0, 0, 5, 70, COLOR_RED);

    /* ===== Red accent — top right block ===== */
    decor_rect(parent, 755, 0, 45, 70, COLOR_RED);

    /* ===== RPM horizontal bar ===== */
    rpm_bar = lv_bar_create(parent);
    lv_obj_set_size(rpm_bar, 580, 26);
    lv_obj_set_pos(rpm_bar, 20, 22);
    lv_bar_set_range(rpm_bar, 0, 10000);
    lv_bar_set_value(rpm_bar, 0, LV_ANIM_OFF);
    /* track */
    lv_obj_set_style_bg_color(rpm_bar, COLOR_DARK_BG, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(rpm_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(rpm_bar, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(rpm_bar, 0, LV_PART_MAIN);
    /* indicator */
    lv_obj_set_style_bg_color(rpm_bar, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(rpm_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(rpm_bar, 0, LV_PART_INDICATOR);

    /* ===== RPM digital readout ===== */
    rpm_label = lv_label_create(parent);
    lv_label_set_text(rpm_label, "0");
    lv_obj_set_style_text_font(rpm_label, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_color(rpm_label, lv_color_white(), 0);
    lv_obj_set_width(rpm_label, 130);
    lv_obj_set_style_text_align(rpm_label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(rpm_label, 610, 6);

    lv_obj_t *rpm_unit = lv_label_create(parent);
    lv_label_set_text(rpm_unit, "RPM");
    lv_obj_set_style_text_font(rpm_unit, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(rpm_unit, COLOR_LABEL_GRY, 0);
    lv_obj_set_pos(rpm_unit, 700, 52);

    /* ===== Red separator lines ===== */
    decor_rect(parent, 0, 70, 800, 3, COLOR_RED);
    decor_rect(parent, 0, 350, 800, 3, COLOR_RED);

    /* ===== Speed — large center display ===== */
    speed_label = lv_label_create(parent);
    lv_label_set_text(speed_label, "0");
    lv_obj_set_style_text_font(speed_label, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(speed_label, lv_color_white(), 0);
    lv_obj_align(speed_label, LV_ALIGN_TOP_MID, 0, 160);

    lv_obj_t *speed_unit = lv_label_create(parent);
    lv_label_set_text(speed_unit, "km/h");
    lv_obj_set_style_text_font(speed_unit, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(speed_unit, COLOR_LABEL_GRY, 0);
    lv_obj_align(speed_unit, LV_ALIGN_TOP_MID, 0, 225);
}

void ui_gauge_set_rpm(uint16_t rpm)
{
    if (rpm > 10000) rpm = 10000;

    int diff = (int)rpm - (int)current_rpm;
    if (diff < 0) diff = -diff;
    if (diff < 50) return;

    uint32_t duration;
    if (diff < 1000)      duration = 80;
    else if (diff < 3000) duration = 150;
    else                  duration = 300;

    lv_anim_init(&rpm_anim);
    lv_anim_set_var(&rpm_anim, rpm_bar);
    lv_anim_set_exec_cb(&rpm_anim, anim_rpm_cb);
    lv_anim_set_values(&rpm_anim, current_rpm, rpm);
    lv_anim_set_time(&rpm_anim, duration);
    lv_anim_set_path_cb(&rpm_anim, lv_anim_path_ease_out);
    lv_anim_start(&rpm_anim);
}

void ui_gauge_set_speed(uint8_t speed)
{
    static uint8_t prev = 255;
    if (speed == prev) return;
    prev = speed;

    char buf[8];
    lv_snprintf(buf, sizeof(buf), "%d", speed);
    lv_label_set_text(speed_label, buf);
    lv_obj_align(speed_label, LV_ALIGN_TOP_MID, 0, 160);
}
