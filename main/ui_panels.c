#include "ui_panels.h"
#include "board_config.h"

#define COLOR_RED       lv_color_make(0xE0, 0x00, 0x00)
#define COLOR_AMBER     lv_color_make(0xFF, 0xC0, 0x00)
#define COLOR_DARK_BG   lv_color_make(0x1A, 0x1A, 0x1A)
#define COLOR_GREY      lv_color_make(0x66, 0x66, 0x66)

static lv_obj_t *coolant_val = NULL;
static lv_obj_t *coolant_lbl = NULL;
static lv_obj_t *intake_val = NULL;
static lv_obj_t *battery_val = NULL;
static lv_obj_t *throttle_bar = NULL;
static lv_obj_t *throttle_val = NULL;
static lv_obj_t *load_bar = NULL;
static lv_obj_t *load_val = NULL;
static lv_obj_t *overheat_led = NULL;
static lv_obj_t *conn_label = NULL;

static vehicle_state_t prev_state = {0};
static bool first_update = true;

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

static lv_color_t coolant_color(int16_t temp)
{
    if (temp < 82)  return lv_palette_main(LV_PALETTE_BLUE);
    if (temp < 95)  return lv_color_white();
    if (temp < 121) return lv_palette_main(LV_PALETTE_ORANGE);
    return COLOR_RED;
}

static lv_obj_t *make_bar(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w)
{
    lv_obj_t *bar = lv_bar_create(parent);
    lv_obj_set_size(bar, w, 14);
    lv_obj_set_pos(bar, x, y);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, COLOR_DARK_BG, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(bar, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, COLOR_AMBER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 0, LV_PART_INDICATOR);
    return bar;
}

void ui_panels_create(lv_obj_t *parent)
{
    /* ===== Info row below speed ===== */
    lv_coord_t info_y = 240;

    /* Coolant (with color + overheat LED) */
    coolant_lbl = lv_label_create(parent);
    lv_label_set_text(coolant_lbl, "COOLANT");
    lv_obj_set_style_text_font(coolant_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(coolant_lbl, COLOR_GREY, 0);
    lv_obj_set_pos(coolant_lbl, 80, info_y + 28);

    coolant_val = lv_label_create(parent);
    lv_label_set_text(coolant_val, "---");
    lv_obj_set_style_text_font(coolant_val, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(coolant_val, lv_color_white(), 0);
    lv_obj_set_pos(coolant_val, 80, info_y);

    overheat_led = lv_led_create(parent);
    lv_obj_set_size(overheat_led, 12, 12);
    lv_obj_set_pos(overheat_led, 60, info_y + 4);
    lv_led_set_color(overheat_led, COLOR_RED);
    lv_led_off(overheat_led);

    /* Intake */
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, "INTAKE");
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, COLOR_GREY, 0);
    lv_obj_set_pos(l, 250, info_y + 28);

    intake_val = lv_label_create(parent);
    lv_label_set_text(intake_val, "---");
    lv_obj_set_style_text_font(intake_val, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(intake_val, lv_color_white(), 0);
    lv_obj_set_pos(intake_val, 250, info_y);

    /* Battery */
    l = lv_label_create(parent);
    lv_label_set_text(l, "BATTERY");
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, COLOR_GREY, 0);
    lv_obj_set_pos(l, 410, info_y + 28);

    battery_val = lv_label_create(parent);
    lv_label_set_text(battery_val, "---");
    lv_obj_set_style_text_font(battery_val, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(battery_val, lv_color_white(), 0);
    lv_obj_set_pos(battery_val, 410, info_y);

    /* ===== Separator ===== */
    decor(parent, 20, 305, 760, 1, COLOR_GREY);

    /* ===== Throttle + Load bars ===== */
    lv_coord_t bar_y = 330;

    l = lv_label_create(parent);
    lv_label_set_text(l, "THROTTLE");
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, COLOR_AMBER, 0);
    lv_obj_set_pos(l, 30, bar_y);

    throttle_bar = make_bar(parent, 140, bar_y + 2, 150);

    throttle_val = lv_label_create(parent);
    lv_label_set_text(throttle_val, "0%");
    lv_obj_set_style_text_font(throttle_val, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(throttle_val, lv_color_white(), 0);
    lv_obj_set_pos(throttle_val, 298, bar_y);

    l = lv_label_create(parent);
    lv_label_set_text(l, "LOAD");
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, COLOR_AMBER, 0);
    lv_obj_set_pos(l, 420, bar_y);

    load_bar = make_bar(parent, 490, bar_y + 2, 150);

    load_val = lv_label_create(parent);
    lv_label_set_text(load_val, "0%");
    lv_obj_set_style_text_font(load_val, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(load_val, lv_color_white(), 0);
    lv_obj_set_pos(load_val, 648, bar_y);

    /* ===== Separator ===== */
    decor(parent, 20, 370, 760, 1, COLOR_GREY);

    /* ===== Bottom strip (Ducati-style amber status) ===== */
    conn_label = lv_label_create(parent);
    lv_label_set_text(conn_label, "ECU: ---");
    lv_obj_set_style_text_font(conn_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(conn_label, COLOR_AMBER, 0);
    lv_obj_set_pos(conn_label, 30, 390);
}

void ui_panels_update(const vehicle_state_t *state)
{
    char buf[32];

    if (!state->ecu_connected) {
        if (first_update || prev_state.ecu_connected) {
            lv_label_set_text(coolant_val, "---");
            lv_obj_set_style_text_color(coolant_val, lv_color_white(), 0);
            lv_label_set_text(intake_val, "---");
            lv_label_set_text(battery_val, "---");
            lv_label_set_text(throttle_val, "---%");
            lv_label_set_text(load_val, "---%");
            lv_label_set_text(conn_label, "ECU: OFFLINE");
            lv_obj_set_style_text_color(conn_label, COLOR_RED, 0);
            lv_bar_set_value(throttle_bar, 0, LV_ANIM_OFF);
            lv_bar_set_value(load_bar, 0, LV_ANIM_OFF);
            lv_led_off(overheat_led);
        }
        prev_state = *state;
        first_update = false;
        return;
    }

    if (first_update || !prev_state.ecu_connected) {
        lv_label_set_text(conn_label, "ECU: ONLINE");
        lv_obj_set_style_text_color(conn_label, COLOR_AMBER, 0);
    }

    if (first_update || state->coolant_temp != prev_state.coolant_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->coolant_temp);
        lv_label_set_text(coolant_val, buf);
        lv_obj_set_style_text_color(coolant_val, coolant_color(state->coolant_temp), 0);
        if (state->coolant_temp >= 121) lv_led_on(overheat_led);
        else lv_led_off(overheat_led);
    }

    if (first_update || state->intake_temp != prev_state.intake_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->intake_temp);
        lv_label_set_text(intake_val, buf);
    }

    if (first_update || (int)(state->battery_volt * 10) != (int)(prev_state.battery_volt * 10)) {
        int vi = (int)state->battery_volt;
        int vf = (int)(state->battery_volt * 10) % 10;
        if (vf < 0) vf = -vf;
        lv_snprintf(buf, sizeof(buf), "%d.%dV", vi, vf);
        lv_label_set_text(battery_val, buf);
    }

    if (first_update || state->throttle_pct != prev_state.throttle_pct) {
        lv_bar_set_value(throttle_bar, state->throttle_pct, LV_ANIM_ON);
        lv_snprintf(buf, sizeof(buf), "%d%%", state->throttle_pct);
        lv_label_set_text(throttle_val, buf);
    }

    if (first_update || state->engine_load != prev_state.engine_load) {
        lv_bar_set_value(load_bar, state->engine_load, LV_ANIM_ON);
        lv_snprintf(buf, sizeof(buf), "%d%%", state->engine_load);
        lv_label_set_text(load_val, buf);
    }

    prev_state = *state;
    first_update = false;
}
