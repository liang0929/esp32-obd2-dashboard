#include "ui_panels.h"
#include "board_config.h"

#define COLOR_RED       lv_color_make(0xE0, 0x00, 0x00)
#define COLOR_DARK_BG   lv_color_make(0x1A, 0x1A, 0x1A)
#define COLOR_LABEL_GRY lv_color_make(0x66, 0x66, 0x66)

static lv_obj_t *coolant_label = NULL;
static lv_obj_t *intake_label = NULL;
static lv_obj_t *battery_label = NULL;
static lv_obj_t *throttle_bar = NULL;
static lv_obj_t *throttle_label = NULL;
static lv_obj_t *load_bar = NULL;
static lv_obj_t *load_label = NULL;
static lv_obj_t *overheat_led = NULL;
static lv_obj_t *conn_label = NULL;

static vehicle_state_t prev_state = {0};
static bool first_update = true;

static lv_color_t coolant_color(int16_t temp)
{
    if (temp < 82)  return lv_palette_main(LV_PALETTE_BLUE);
    if (temp < 95)  return lv_color_white();
    if (temp < 121) return lv_palette_main(LV_PALETTE_ORANGE);
    return COLOR_RED;
}

static void create_title(lv_obj_t *parent, const char *text, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl, COLOR_LABEL_GRY, 0);
    lv_obj_set_pos(lbl, x, y);
}

void ui_panels_create(lv_obj_t *parent)
{
    /* Bottom info zone: y=353 to y=480 */
    lv_coord_t ty = 362;  /* title row */
    lv_coord_t vy = 382;  /* value row */

    /* ---- COOLANT ---- */
    create_title(parent, "COOLANT", 20, ty);
    coolant_label = lv_label_create(parent);
    lv_label_set_text(coolant_label, "---");
    lv_obj_set_style_text_font(coolant_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(coolant_label, lv_color_white(), 0);
    lv_obj_set_pos(coolant_label, 20, vy);

    /* ---- INTAKE ---- */
    create_title(parent, "INTAKE", 160, ty);
    intake_label = lv_label_create(parent);
    lv_label_set_text(intake_label, "---");
    lv_obj_set_style_text_font(intake_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(intake_label, lv_color_white(), 0);
    lv_obj_set_pos(intake_label, 160, vy);

    /* ---- BATTERY ---- */
    create_title(parent, "BATTERY", 300, ty);
    battery_label = lv_label_create(parent);
    lv_label_set_text(battery_label, "---");
    lv_obj_set_style_text_font(battery_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(battery_label, lv_color_white(), 0);
    lv_obj_set_pos(battery_label, 300, vy);

    /* ---- THROTTLE ---- */
    create_title(parent, "THROTTLE", 440, ty);
    throttle_bar = lv_bar_create(parent);
    lv_obj_set_size(throttle_bar, 110, 16);
    lv_obj_set_pos(throttle_bar, 440, vy + 4);
    lv_bar_set_range(throttle_bar, 0, 100);
    lv_bar_set_value(throttle_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(throttle_bar, COLOR_DARK_BG, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(throttle_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(throttle_bar, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(throttle_bar, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_color(throttle_bar, COLOR_RED, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(throttle_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(throttle_bar, 0, LV_PART_INDICATOR);

    throttle_label = lv_label_create(parent);
    lv_label_set_text(throttle_label, "0%");
    lv_obj_set_style_text_font(throttle_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(throttle_label, lv_color_white(), 0);
    lv_obj_set_pos(throttle_label, 558, vy + 2);

    /* ---- LOAD ---- */
    create_title(parent, "LOAD", 620, ty);
    load_bar = lv_bar_create(parent);
    lv_obj_set_size(load_bar, 110, 16);
    lv_obj_set_pos(load_bar, 620, vy + 4);
    lv_bar_set_range(load_bar, 0, 100);
    lv_bar_set_value(load_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(load_bar, COLOR_DARK_BG, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(load_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(load_bar, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(load_bar, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_color(load_bar, COLOR_RED, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(load_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(load_bar, 0, LV_PART_INDICATOR);

    load_label = lv_label_create(parent);
    lv_label_set_text(load_label, "0%");
    lv_obj_set_style_text_font(load_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(load_label, lv_color_white(), 0);
    lv_obj_set_pos(load_label, 738, vy + 2);

    /* ---- Overheat LED ---- */
    overheat_led = lv_led_create(parent);
    lv_obj_set_size(overheat_led, 16, 16);
    lv_obj_set_pos(overheat_led, 120, vy + 2);
    lv_led_set_color(overheat_led, COLOR_RED);
    lv_led_off(overheat_led);

    /* ---- ECU connection ---- */
    conn_label = lv_label_create(parent);
    lv_label_set_text(conn_label, "ECU: ---");
    lv_obj_set_style_text_font(conn_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(conn_label, COLOR_LABEL_GRY, 0);
    lv_obj_set_pos(conn_label, 20, 445);
}

void ui_panels_update(const vehicle_state_t *state)
{
    char buf[32];

    if (!state->ecu_connected) {
        if (first_update || prev_state.ecu_connected) {
            lv_label_set_text(coolant_label, "---");
            lv_obj_set_style_text_color(coolant_label, lv_color_white(), 0);
            lv_label_set_text(intake_label, "---");
            lv_label_set_text(battery_label, "---");
            lv_label_set_text(throttle_label, "---%");
            lv_label_set_text(load_label, "---%");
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

    /* ECU status */
    if (first_update || !prev_state.ecu_connected) {
        lv_label_set_text(conn_label, "ECU: ONLINE");
        lv_obj_set_style_text_color(conn_label, lv_palette_main(LV_PALETTE_GREEN), 0);
    }

    /* Coolant */
    if (first_update || state->coolant_temp != prev_state.coolant_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->coolant_temp);
        lv_label_set_text(coolant_label, buf);
        lv_obj_set_style_text_color(coolant_label, coolant_color(state->coolant_temp), 0);
        if (state->coolant_temp >= 121) lv_led_on(overheat_led);
        else lv_led_off(overheat_led);
    }

    /* Intake */
    if (first_update || state->intake_temp != prev_state.intake_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->intake_temp);
        lv_label_set_text(intake_label, buf);
    }

    /* Battery */
    if (first_update || (int)(state->battery_volt * 10) != (int)(prev_state.battery_volt * 10)) {
        int vi = (int)state->battery_volt;
        int vf = (int)(state->battery_volt * 10) % 10;
        if (vf < 0) vf = -vf;
        lv_snprintf(buf, sizeof(buf), "%d.%dV", vi, vf);
        lv_label_set_text(battery_label, buf);
    }

    /* Throttle */
    if (first_update || state->throttle_pct != prev_state.throttle_pct) {
        lv_bar_set_value(throttle_bar, state->throttle_pct, LV_ANIM_ON);
        lv_snprintf(buf, sizeof(buf), "%d%%", state->throttle_pct);
        lv_label_set_text(throttle_label, buf);
    }

    /* Engine load */
    if (first_update || state->engine_load != prev_state.engine_load) {
        lv_bar_set_value(load_bar, state->engine_load, LV_ANIM_ON);
        lv_snprintf(buf, sizeof(buf), "%d%%", state->engine_load);
        lv_label_set_text(load_label, buf);
    }

    prev_state = *state;
    first_update = false;
}
