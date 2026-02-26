#include "ui_panels.h"
#include "board_config.h"

static lv_obj_t *speed_label = NULL;
static lv_obj_t *coolant_label = NULL;
static lv_obj_t *battery_label = NULL;
static lv_obj_t *intake_label = NULL;
static lv_obj_t *throttle_bar = NULL;
static lv_obj_t *throttle_label = NULL;
static lv_obj_t *load_bar = NULL;
static lv_obj_t *load_label = NULL;
static lv_obj_t *overheat_led = NULL;
static lv_obj_t *conn_label = NULL;

/* Cached previous values to avoid redundant updates */
static vehicle_state_t prev_state = {0};
static bool first_update = true;

static lv_color_t coolant_color(int16_t temp)
{
    if (temp < 82)  return lv_palette_main(LV_PALETTE_BLUE);
    if (temp < 95)  return lv_color_white();
    if (temp < 121) return lv_palette_main(LV_PALETTE_ORANGE);
    return lv_palette_main(LV_PALETTE_RED);
}

static lv_obj_t *create_info_label(lv_obj_t *parent, const char *title, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *title_lbl = lv_label_create(parent);
    lv_label_set_text(title_lbl, title);
    lv_obj_set_style_text_font(title_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(title_lbl, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_pos(title_lbl, x, y);

    lv_obj_t *val_lbl = lv_label_create(parent);
    lv_label_set_text(val_lbl, "---");
    lv_obj_set_style_text_font(val_lbl, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(val_lbl, lv_color_white(), 0);
    lv_obj_set_pos(val_lbl, x, y + 18);

    return val_lbl;
}

static lv_obj_t *create_bar_with_label(lv_obj_t *parent, const char *title,
                                        lv_coord_t x, lv_coord_t y,
                                        lv_obj_t **out_label)
{
    lv_obj_t *title_lbl = lv_label_create(parent);
    lv_label_set_text(title_lbl, title);
    lv_obj_set_style_text_font(title_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(title_lbl, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_pos(title_lbl, x, y);

    lv_obj_t *bar = lv_bar_create(parent);
    lv_obj_set_size(bar, 180, 16);
    lv_obj_set_pos(bar, x, y + 20);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, lv_palette_darken(LV_PALETTE_GREY, 3), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, lv_palette_main(LV_PALETTE_GREEN), LV_PART_INDICATOR);

    *out_label = lv_label_create(parent);
    lv_label_set_text(*out_label, "0%");
    lv_obj_set_style_text_font(*out_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(*out_label, lv_color_white(), 0);
    lv_obj_set_pos(*out_label, x + 190, y + 18);

    return bar;
}

void ui_panels_create(lv_obj_t *parent)
{
    lv_coord_t right_x = 400;

    /* Speed - large display */
    lv_obj_t *spd_title = lv_label_create(parent);
    lv_label_set_text(spd_title, "km/h");
    lv_obj_set_style_text_font(spd_title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(spd_title, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_pos(spd_title, right_x + 120, 30);

    speed_label = lv_label_create(parent);
    lv_label_set_text(speed_label, "0");
    lv_obj_set_style_text_font(speed_label, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_color(speed_label, lv_color_white(), 0);
    lv_obj_set_pos(speed_label, right_x + 40, 50);

    /* Coolant temp */
    coolant_label = create_info_label(parent, "COOLANT", right_x, 120);

    /* Battery voltage */
    battery_label = create_info_label(parent, "BATTERY", right_x + 200, 120);

    /* Intake temp */
    intake_label = create_info_label(parent, "INTAKE", right_x, 185);

    /* Throttle bar */
    throttle_bar = create_bar_with_label(parent, "THROTTLE", right_x, 250, &throttle_label);

    /* Engine load bar */
    load_bar = create_bar_with_label(parent, "LOAD", right_x, 310, &load_label);

    /* Overheat LED */
    overheat_led = lv_led_create(parent);
    lv_obj_set_size(overheat_led, 20, 20);
    lv_obj_set_pos(overheat_led, right_x + 200, 190);
    lv_led_set_color(overheat_led, lv_palette_main(LV_PALETTE_RED));
    lv_led_off(overheat_led);

    /* Connection status */
    conn_label = lv_label_create(parent);
    lv_label_set_text(conn_label, "ECU: ---");
    lv_obj_set_style_text_font(conn_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(conn_label, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_pos(conn_label, right_x, 420);
}

void ui_panels_update(const vehicle_state_t *state)
{
    char buf[32];

    if (!state->ecu_connected) {
        if (first_update || prev_state.ecu_connected) {
            lv_label_set_text(speed_label, "---");
            lv_label_set_text(coolant_label, "---");
            lv_label_set_text(battery_label, "---");
            lv_label_set_text(intake_label, "---");
            lv_label_set_text(throttle_label, "---%");
            lv_label_set_text(load_label, "---%");
            lv_label_set_text(conn_label, "ECU: OFFLINE");
            lv_obj_set_style_text_color(conn_label, lv_palette_main(LV_PALETTE_RED), 0);
            lv_bar_set_value(throttle_bar, 0, LV_ANIM_OFF);
            lv_bar_set_value(load_bar, 0, LV_ANIM_OFF);
            lv_led_off(overheat_led);
        }
        prev_state = *state;
        first_update = false;
        return;
    }

    /* Connection status */
    if (first_update || !prev_state.ecu_connected) {
        lv_label_set_text(conn_label, "ECU: ONLINE");
        lv_obj_set_style_text_color(conn_label, lv_palette_main(LV_PALETTE_GREEN), 0);
    }

    /* Speed */
    if (first_update || state->speed_kmh != prev_state.speed_kmh) {
        lv_snprintf(buf, sizeof(buf), "%d", state->speed_kmh);
        lv_label_set_text(speed_label, buf);
    }

    /* Coolant temp with color coding */
    if (first_update || state->coolant_temp != prev_state.coolant_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->coolant_temp);
        lv_label_set_text(coolant_label, buf);
        lv_obj_set_style_text_color(coolant_label, coolant_color(state->coolant_temp), 0);

        if (state->coolant_temp >= 121) {
            lv_led_on(overheat_led);
        } else {
            lv_led_off(overheat_led);
        }
    }

    /* Battery voltage */
    if (first_update || (int)(state->battery_volt * 10) != (int)(prev_state.battery_volt * 10)) {
        int volt_int = (int)state->battery_volt;
        int volt_frac = (int)(state->battery_volt * 10) % 10;
        if (volt_frac < 0) volt_frac = -volt_frac;
        lv_snprintf(buf, sizeof(buf), "%d.%dV", volt_int, volt_frac);
        lv_label_set_text(battery_label, buf);
    }

    /* Intake temp */
    if (first_update || state->intake_temp != prev_state.intake_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->intake_temp);
        lv_label_set_text(intake_label, buf);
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
