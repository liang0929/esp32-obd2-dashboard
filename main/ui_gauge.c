#include "ui_gauge.h"
#include "board_config.h"
#include <inttypes.h>

static lv_obj_t *meter = NULL;
static lv_meter_indicator_t *indic_needle = NULL;
static lv_obj_t *rpm_label = NULL;

static uint16_t current_rpm = 0;
static lv_anim_t rpm_anim;
static bool anim_active = false;

static void anim_set_needle(void *obj, int32_t value)
{
    (void)obj;
    lv_meter_set_indicator_value(meter, indic_needle, value);

    char buf[8];
    lv_snprintf(buf, sizeof(buf), "%" PRId32, value);
    lv_label_set_text(rpm_label, buf);

    current_rpm = (uint16_t)value;
}

void ui_gauge_create(lv_obj_t *parent)
{
    meter = lv_meter_create(parent);
    lv_obj_set_size(meter, 340, 340);
    lv_obj_align(meter, LV_ALIGN_LEFT_MID, 30, 0);
    lv_obj_set_style_bg_color(meter, lv_color_black(), 0);
    lv_obj_set_style_border_width(meter, 0, 0);

    /* Scale: 270 deg, 0-10000 RPM */
    lv_meter_scale_t *scale = lv_meter_add_scale(meter);
    lv_meter_set_scale_ticks(meter, scale, 51, 2, 10, lv_color_white());
    lv_meter_set_scale_major_ticks(meter, scale, 5, 3, 18, lv_color_white(), 12);
    lv_meter_set_scale_range(meter, scale, 0, 10000, 270, 135);

    /* Green zone: 0-5500 */
    lv_meter_indicator_t *green_arc = lv_meter_add_arc(meter, scale, 8, lv_palette_main(LV_PALETTE_GREEN), 0);
    lv_meter_set_indicator_start_value(meter, green_arc, 0);
    lv_meter_set_indicator_end_value(meter, green_arc, 5500);

    /* Yellow zone: 5500-7000 */
    lv_meter_indicator_t *yellow_arc = lv_meter_add_arc(meter, scale, 8, lv_palette_main(LV_PALETTE_YELLOW), 0);
    lv_meter_set_indicator_start_value(meter, yellow_arc, 5500);
    lv_meter_set_indicator_end_value(meter, yellow_arc, 7000);

    /* Red zone: 7000-10000 */
    lv_meter_indicator_t *red_arc = lv_meter_add_arc(meter, scale, 8, lv_palette_main(LV_PALETTE_RED), 0);
    lv_meter_set_indicator_start_value(meter, red_arc, 7000);
    lv_meter_set_indicator_end_value(meter, red_arc, 10000);

    /* Needle */
    indic_needle = lv_meter_add_needle_line(meter, scale, 3, lv_palette_main(LV_PALETTE_RED), -10);
    lv_meter_set_indicator_value(meter, indic_needle, 0);

    /* RPM digital readout at center */
    rpm_label = lv_label_create(meter);
    lv_label_set_text(rpm_label, "0");
    lv_obj_set_style_text_font(rpm_label, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(rpm_label, lv_color_white(), 0);
    lv_obj_align(rpm_label, LV_ALIGN_CENTER, 0, 50);

    /* "RPM" sub-label */
    lv_obj_t *unit_label = lv_label_create(meter);
    lv_label_set_text(unit_label, "RPM");
    lv_obj_set_style_text_font(unit_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(unit_label, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_align(unit_label, LV_ALIGN_CENTER, 0, 80);
}

void ui_gauge_set_rpm(uint16_t rpm)
{
    if (rpm > 10000) rpm = 10000;

    int diff = (int)rpm - (int)current_rpm;
    if (diff < 0) diff = -diff;

    /* Anti-jitter: ignore tiny changes */
    if (diff < 50) return;

    /* Determine animation duration based on delta */
    uint32_t duration;
    if (diff < 1000) duration = 80;
    else if (diff < 3000) duration = 150;
    else duration = 300;

    lv_anim_init(&rpm_anim);
    lv_anim_set_var(&rpm_anim, meter);
    lv_anim_set_exec_cb(&rpm_anim, anim_set_needle);
    lv_anim_set_values(&rpm_anim, current_rpm, rpm);
    lv_anim_set_time(&rpm_anim, duration);
    lv_anim_set_path_cb(&rpm_anim, lv_anim_path_ease_out);
    lv_anim_start(&rpm_anim);
    anim_active = true;
}
