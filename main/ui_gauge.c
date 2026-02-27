#include "ui_gauge.h"
#include "board_config.h"
#include <inttypes.h>

#define COLOR_CYAN      lv_color_make(0x00, 0xB4, 0xFF)
#define COLOR_RED       lv_color_make(0xE0, 0x00, 0x00)
#define COLOR_DARK_BG   lv_color_make(0x1A, 0x1A, 0x1A)
#define COLOR_GREY      lv_color_make(0x66, 0x66, 0x66)

/* RPM bar geometry */
#define BAR_X   40
#define BAR_W   710
#define BAR_Y   40
#define BAR_H   25

static lv_obj_t *rpm_bar = NULL;
static lv_obj_t *rpm_label = NULL;
static lv_obj_t *speed_label = NULL;

static uint16_t current_rpm = 0;
static lv_anim_t rpm_anim;

static lv_obj_t *decor(lv_obj_t *p, lv_coord_t x, lv_coord_t y,
                        lv_coord_t w, lv_coord_t h, lv_color_t c)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(o, w, h);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_bg_color(o, c, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

static void anim_rpm_cb(void *obj, int32_t value)
{
    (void)obj;
    lv_bar_set_value(rpm_bar, value, LV_ANIM_OFF);

    char buf[8];
    lv_snprintf(buf, sizeof(buf), "%" PRId32, value);
    lv_label_set_text(rpm_label, buf);

    /* cyan < 7000, red >= 7000 (redline) */
    lv_color_t c = (value >= 7000) ? COLOR_RED : COLOR_CYAN;
    lv_obj_set_style_bg_color(rpm_bar, c, LV_PART_INDICATOR);

    current_rpm = (uint16_t)value;
}

void ui_gauge_create(lv_obj_t *parent)
{
    /* ===== RPM scale numbers + tick marks ===== */
    const char *nums[] = {"1","2","3","4","5","6","7","8","9","10"};
    for (int i = 0; i < 10; i++) {
        int x = BAR_X + (i + 1) * BAR_W / 10;

        /* number */
        lv_obj_t *n = lv_label_create(parent);
        lv_label_set_text(n, nums[i]);
        lv_obj_set_style_text_font(n, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(n, lv_color_white(), 0);
        lv_obj_set_width(n, 30);
        lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(n, x - 15, 6);

        /* tick mark */
        decor(parent, x - 1, 28, 2, 10, lv_color_white());
    }

    /* "RPM x1000" label */
    lv_obj_t *rpm_unit = lv_label_create(parent);
    lv_label_set_text(rpm_unit, "RPM x1000");
    lv_obj_set_style_text_font(rpm_unit, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(rpm_unit, COLOR_GREY, 0);
    lv_obj_set_pos(rpm_unit, 660, 72);

    /* ===== RPM bar ===== */
    rpm_bar = lv_bar_create(parent);
    lv_obj_set_size(rpm_bar, BAR_W, BAR_H);
    lv_obj_set_pos(rpm_bar, BAR_X, BAR_Y);
    lv_bar_set_range(rpm_bar, 0, 10000);
    lv_bar_set_value(rpm_bar, 0, LV_ANIM_OFF);
    /* track */
    lv_obj_set_style_bg_color(rpm_bar, COLOR_DARK_BG, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(rpm_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(rpm_bar, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(rpm_bar, 0, LV_PART_MAIN);
    /* indicator */
    lv_obj_set_style_bg_color(rpm_bar, COLOR_CYAN, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(rpm_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(rpm_bar, 0, LV_PART_INDICATOR);

    /* ===== RPM digital readout (smaller, right side) ===== */
    rpm_label = lv_label_create(parent);
    lv_label_set_text(rpm_label, "0");
    lv_obj_set_style_text_font(rpm_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(rpm_label, COLOR_CYAN, 0);
    lv_obj_set_width(rpm_label, 80);
    lv_obj_set_style_text_align(rpm_label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(rpm_label, 570, 70);

    /* ===== Separator line below RPM ===== */
    decor(parent, 0, 97, 800, 1, COLOR_GREY);

    /* ===== Speed display (center) ===== */
    speed_label = lv_label_create(parent);
    lv_label_set_text(speed_label, "0");
    lv_obj_set_style_text_font(speed_label, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(speed_label, lv_color_white(), 0);
    lv_obj_align(speed_label, LV_ALIGN_TOP_MID, -30, 140);

    lv_obj_t *spd_unit = lv_label_create(parent);
    lv_label_set_text(spd_unit, "km/h");
    lv_obj_set_style_text_font(spd_unit, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(spd_unit, COLOR_GREY, 0);
    lv_obj_align(spd_unit, LV_ALIGN_TOP_MID, 50, 155);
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
    lv_obj_align(speed_label, LV_ALIGN_TOP_MID, -30, 140);
}
