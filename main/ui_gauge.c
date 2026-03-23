#include "ui_gauge.h"
#include "board_config.h"
#include <inttypes.h>
#include <math.h>

#define COLOR_CYAN      lv_color_make(0x00, 0xB4, 0xFF)
#define COLOR_RED       lv_color_make(0xE0, 0x00, 0x00)
#define COLOR_AMBER     lv_color_make(0xFF, 0xC0, 0x00)
#define COLOR_DARK_BG   lv_color_make(0x1A, 0x1A, 0x1A)
#define COLOR_GREY      lv_color_make(0x66, 0x66, 0x66)

/* Arc geometry — shared between street and track pages */
#define ARC_CX      400
#define ARC_CY      (-500)
#define ARC_R       600
#define ARC_W       22
#define ARC_BG_S    50
#define ARC_BG_E    130
#define ARC_SPAN    (ARC_BG_E - ARC_BG_S)
#define NUM_R       (ARC_R + 50)
#define DEG2RAD(d)  ((d) * 3.14159265f / 180.0f)

/* ================================================================
 *  Shared helpers
 * ================================================================ */

static lv_obj_t *make_decor(lv_obj_t *p, lv_coord_t x, lv_coord_t y,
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

/* Create RPM arc + scale numbers on a given parent.
 * Returns the arc object. rpm_lbl receives the digital readout label. */
static lv_obj_t *create_rpm_arc(lv_obj_t *parent, lv_obj_t **rpm_lbl)
{
    int arc_size = ARC_R * 2;

    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_set_size(arc, arc_size, arc_size);
    lv_obj_set_pos(arc, ARC_CX - ARC_R, ARC_CY - ARC_R);
    lv_arc_set_bg_angles(arc, ARC_BG_S, ARC_BG_E);
    lv_arc_set_mode(arc, LV_ARC_MODE_REVERSE);
    lv_arc_set_range(arc, 0, 10000);
    lv_arc_set_value(arc, 0);
    lv_obj_set_style_arc_color(arc, COLOR_DARK_BG, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, ARC_W, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, false, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, COLOR_CYAN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc, ARC_W, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, false, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, 0, LV_PART_KNOB);
    lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    /* Scale numbers */
    const char *nums[] = {"1","2","3","4","5","6","7","8","9","10"};
    for (int i = 0; i < 10; i++) {
        float angle = (float)ARC_BG_E - (float)(i + 1) * (float)ARC_SPAN / 10.0f;
        float rad = DEG2RAD(angle);
        int nx = ARC_CX + (int)(NUM_R * cosf(rad));
        int ny = ARC_CY + (int)(NUM_R * sinf(rad));
        lv_obj_t *n = lv_label_create(parent);
        lv_label_set_text(n, nums[i]);
        lv_obj_set_style_text_font(n, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(n, (i >= 6) ? COLOR_RED : lv_color_white(), 0);
        lv_obj_set_width(n, 30);
        lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(n, nx - 15, ny - 8);
    }

    /* RPM x1000 label */
    lv_obj_t *unit = lv_label_create(parent);
    lv_label_set_text(unit, "RPM x1000");
    lv_obj_set_style_text_font(unit, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(unit, COLOR_GREY, 0);
    lv_obj_set_pos(unit, 650, 120);

    /* Digital RPM readout */
    *rpm_lbl = lv_label_create(parent);
    lv_label_set_text(*rpm_lbl, "0");
    lv_obj_set_style_text_font(*rpm_lbl, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(*rpm_lbl, COLOR_CYAN, 0);
    lv_obj_set_width(*rpm_lbl, 80);
    lv_obj_set_style_text_align(*rpm_lbl, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(*rpm_lbl, 560, 118);

    return arc;
}

/* Animated RPM update helper */
typedef struct {
    lv_obj_t *arc;
    lv_obj_t *label;
    uint16_t current_rpm;
    lv_anim_t anim;
} rpm_ctx_t;

static void anim_rpm_cb(void *var, int32_t value)
{
    rpm_ctx_t *ctx = (rpm_ctx_t *)var;
    lv_arc_set_value(ctx->arc, value);

    char buf[8];
    lv_snprintf(buf, sizeof(buf), "%" PRId32, value);
    lv_label_set_text(ctx->label, buf);

    lv_color_t c = (value >= 7000) ? COLOR_RED : COLOR_CYAN;
    lv_obj_set_style_arc_color(ctx->arc, c, LV_PART_INDICATOR);
    ctx->current_rpm = (uint16_t)value;
}

static void rpm_ctx_set(rpm_ctx_t *ctx, uint16_t rpm)
{
    if (rpm > 10000) rpm = 10000;
    int diff = (int)rpm - (int)ctx->current_rpm;
    if (diff < 0) diff = -diff;
    if (diff < 50) return;

    uint32_t duration;
    if (diff < 1000)      duration = 80;
    else if (diff < 3000) duration = 150;
    else                  duration = 300;

    lv_anim_init(&ctx->anim);
    lv_anim_set_var(&ctx->anim, ctx);
    lv_anim_set_exec_cb(&ctx->anim, anim_rpm_cb);
    lv_anim_set_values(&ctx->anim, ctx->current_rpm, rpm);
    lv_anim_set_time(&ctx->anim, duration);
    lv_anim_set_path_cb(&ctx->anim, lv_anim_path_ease_out);
    lv_anim_start(&ctx->anim);
}

/* ================================================================
 *  Page 1: Street
 * ================================================================ */

static rpm_ctx_t street_rpm;
static lv_obj_t *street_speed = NULL;
static lv_obj_t *street_coolant_val = NULL;
static lv_obj_t *street_coolant_lbl = NULL;
static lv_obj_t *street_battery_val = NULL;
static lv_obj_t *street_overheat_led = NULL;
static lv_obj_t *street_conn_label = NULL;

static vehicle_state_t street_prev = {0};
static bool street_first = true;

void ui_page_street_create(lv_obj_t *parent)
{
    /* RPM arc */
    street_rpm.arc = create_rpm_arc(parent, &street_rpm.label);
    street_rpm.current_rpm = 0;

    /* Separator below tach */
    make_decor(parent, 0, 170, 800, 1, COLOR_GREY);

    /* Speed (center, large) */
    street_speed = lv_label_create(parent);
    lv_label_set_text(street_speed, "0");
    lv_obj_set_style_text_font(street_speed, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(street_speed, lv_color_white(), 0);
    lv_obj_align(street_speed, LV_ALIGN_TOP_MID, -30, 195);

    lv_obj_t *spd_unit = lv_label_create(parent);
    lv_label_set_text(spd_unit, "km/h");
    lv_obj_set_style_text_font(spd_unit, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(spd_unit, COLOR_GREY, 0);
    lv_obj_align(spd_unit, LV_ALIGN_TOP_MID, 50, 210);

    /* Info row */
    lv_coord_t info_y = 280;

    /* Coolant */
    street_coolant_lbl = lv_label_create(parent);
    lv_label_set_text(street_coolant_lbl, "COOLANT");
    lv_obj_set_style_text_font(street_coolant_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(street_coolant_lbl, COLOR_GREY, 0);
    lv_obj_set_pos(street_coolant_lbl, 200, info_y + 36);

    street_coolant_val = lv_label_create(parent);
    lv_label_set_text(street_coolant_val, "---");
    lv_obj_set_style_text_font(street_coolant_val, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(street_coolant_val, lv_color_white(), 0);
    lv_obj_set_pos(street_coolant_val, 200, info_y);

    street_overheat_led = lv_led_create(parent);
    lv_obj_set_size(street_overheat_led, 12, 12);
    lv_obj_set_pos(street_overheat_led, 180, info_y + 8);
    lv_led_set_color(street_overheat_led, COLOR_RED);
    lv_led_off(street_overheat_led);

    /* Battery */
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, "BATTERY");
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, COLOR_GREY, 0);
    lv_obj_set_pos(l, 460, info_y + 36);

    street_battery_val = lv_label_create(parent);
    lv_label_set_text(street_battery_val, "---");
    lv_obj_set_style_text_font(street_battery_val, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(street_battery_val, lv_color_white(), 0);
    lv_obj_set_pos(street_battery_val, 460, info_y);

    /* Separator */
    make_decor(parent, 20, 370, 760, 1, COLOR_GREY);

    /* ECU status */
    street_conn_label = lv_label_create(parent);
    lv_label_set_text(street_conn_label, "ECU: ---");
    lv_obj_set_style_text_font(street_conn_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(street_conn_label, COLOR_AMBER, 0);
    lv_obj_set_pos(street_conn_label, 30, 390);
}

void ui_page_street_update(const vehicle_state_t *state)
{
    char buf[32];

    if (!state->ecu_connected) {
        if (street_first || street_prev.ecu_connected) {
            lv_label_set_text(street_coolant_val, "---");
            lv_obj_set_style_text_color(street_coolant_val, lv_color_white(), 0);
            lv_label_set_text(street_battery_val, "---");
            lv_label_set_text(street_conn_label, "ECU: OFFLINE");
            lv_obj_set_style_text_color(street_conn_label, COLOR_RED, 0);
            lv_led_off(street_overheat_led);
        }
        street_prev = *state;
        street_first = false;
        return;
    }

    if (street_first || !street_prev.ecu_connected) {
        lv_label_set_text(street_conn_label, "ECU: ONLINE");
        lv_obj_set_style_text_color(street_conn_label, COLOR_AMBER, 0);
    }

    rpm_ctx_set(&street_rpm, state->rpm);

    if (street_first || state->speed_kmh != street_prev.speed_kmh) {
        lv_snprintf(buf, sizeof(buf), "%d", state->speed_kmh);
        lv_label_set_text(street_speed, buf);
        lv_obj_align(street_speed, LV_ALIGN_TOP_MID, -30, 195);
    }

    if (street_first || state->coolant_temp != street_prev.coolant_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->coolant_temp);
        lv_label_set_text(street_coolant_val, buf);
        lv_obj_set_style_text_color(street_coolant_val, coolant_color(state->coolant_temp), 0);
        if (state->coolant_temp >= 121) lv_led_on(street_overheat_led);
        else lv_led_off(street_overheat_led);
    }

    if (street_first || (int)(state->battery_volt * 10) != (int)(street_prev.battery_volt * 10)) {
        int vi = (int)state->battery_volt;
        int vf = (int)(state->battery_volt * 10) % 10;
        if (vf < 0) vf = -vf;
        lv_snprintf(buf, sizeof(buf), "%d.%dV", vi, vf);
        lv_label_set_text(street_battery_val, buf);
    }

    street_prev = *state;
    street_first = false;
}

/* ================================================================
 *  Page 2: Track
 * ================================================================ */

static rpm_ctx_t track_rpm;
static lv_obj_t *track_speed = NULL;
static lv_obj_t *track_coolant_val = NULL;
static lv_obj_t *track_throttle_bar = NULL;
static lv_obj_t *track_throttle_val = NULL;
static lv_obj_t *track_map_bar = NULL;
static lv_obj_t *track_map_val = NULL;

static vehicle_state_t track_prev = {0};
static bool track_first = true;

void ui_page_track_create(lv_obj_t *parent)
{
    /* RPM arc */
    track_rpm.arc = create_rpm_arc(parent, &track_rpm.label);
    track_rpm.current_rpm = 0;

    /* Separator below tach */
    make_decor(parent, 0, 170, 800, 1, COLOR_GREY);

    /* Speed (smaller, left side) */
    track_speed = lv_label_create(parent);
    lv_label_set_text(track_speed, "0");
    lv_obj_set_style_text_font(track_speed, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_color(track_speed, lv_color_white(), 0);
    lv_obj_set_pos(track_speed, 40, 185);

    lv_obj_t *spd_unit = lv_label_create(parent);
    lv_label_set_text(spd_unit, "km/h");
    lv_obj_set_style_text_font(spd_unit, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(spd_unit, COLOR_GREY, 0);
    lv_obj_set_pos(spd_unit, 40, 225);

    /* Coolant (compact, right side) */
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, "COOLANT");
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, COLOR_GREY, 0);
    lv_obj_set_pos(l, 640, 225);

    track_coolant_val = lv_label_create(parent);
    lv_label_set_text(track_coolant_val, "---");
    lv_obj_set_style_text_font(track_coolant_val, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(track_coolant_val, lv_color_white(), 0);
    lv_obj_set_pos(track_coolant_val, 640, 190);

    /* Separator */
    make_decor(parent, 20, 260, 760, 1, COLOR_GREY);

    /* Throttle bar */
    lv_coord_t bar_y = 285;
    l = lv_label_create(parent);
    lv_label_set_text(l, "THROTTLE");
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, COLOR_AMBER, 0);
    lv_obj_set_pos(l, 30, bar_y);

    track_throttle_bar = make_bar(parent, 140, bar_y + 2, 200);

    track_throttle_val = lv_label_create(parent);
    lv_label_set_text(track_throttle_val, "0%");
    lv_obj_set_style_text_font(track_throttle_val, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(track_throttle_val, lv_color_white(), 0);
    lv_obj_set_pos(track_throttle_val, 350, bar_y);

    /* MAP bar */
    l = lv_label_create(parent);
    lv_label_set_text(l, "MAP");
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, COLOR_AMBER, 0);
    lv_obj_set_pos(l, 420, bar_y);

    track_map_bar = make_bar(parent, 480, bar_y + 2, 200);
    lv_bar_set_range(track_map_bar, 0, 105);

    track_map_val = lv_label_create(parent);
    lv_label_set_text(track_map_val, "0 kPa");
    lv_obj_set_style_text_font(track_map_val, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(track_map_val, lv_color_white(), 0);
    lv_obj_set_pos(track_map_val, 690, bar_y);

    /* Separator */
    make_decor(parent, 20, 330, 760, 1, COLOR_GREY);
}

void ui_page_track_update(const vehicle_state_t *state)
{
    char buf[32];

    if (!state->ecu_connected) {
        if (track_first || track_prev.ecu_connected) {
            lv_label_set_text(track_coolant_val, "---");
            lv_obj_set_style_text_color(track_coolant_val, lv_color_white(), 0);
            lv_label_set_text(track_throttle_val, "---%");
            lv_label_set_text(track_map_val, "--- kPa");
            lv_bar_set_value(track_throttle_bar, 0, LV_ANIM_OFF);
            lv_bar_set_value(track_map_bar, 0, LV_ANIM_OFF);
        }
        track_prev = *state;
        track_first = false;
        return;
    }

    rpm_ctx_set(&track_rpm, state->rpm);

    if (track_first || state->speed_kmh != track_prev.speed_kmh) {
        lv_snprintf(buf, sizeof(buf), "%d", state->speed_kmh);
        lv_label_set_text(track_speed, buf);
    }

    if (track_first || state->coolant_temp != track_prev.coolant_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->coolant_temp);
        lv_label_set_text(track_coolant_val, buf);
        lv_obj_set_style_text_color(track_coolant_val, coolant_color(state->coolant_temp), 0);
    }

    if (track_first || state->throttle_pct != track_prev.throttle_pct) {
        lv_bar_set_value(track_throttle_bar, state->throttle_pct, LV_ANIM_ON);
        lv_snprintf(buf, sizeof(buf), "%d%%", state->throttle_pct);
        lv_label_set_text(track_throttle_val, buf);
    }

    if (track_first || state->map_kpa != track_prev.map_kpa) {
        lv_bar_set_value(track_map_bar, state->map_kpa, LV_ANIM_ON);
        lv_snprintf(buf, sizeof(buf), "%d kPa", state->map_kpa);
        lv_label_set_text(track_map_val, buf);
    }

    track_prev = *state;
    track_first = false;
}

/* ================================================================
 *  Page 3: Info (diagnostic text list)
 * ================================================================ */

static lv_obj_t *info_labels[10];  /* value labels */
static lv_obj_t *info_conn = NULL;
static vehicle_state_t info_prev = {0};
static bool info_first = true;

void ui_page_info_create(lv_obj_t *parent)
{
    /* Title */
    lv_obj_t *title = lv_label_create(parent);
    lv_label_set_text(title, "DIAGNOSTICS");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, COLOR_AMBER, 0);
    lv_obj_set_pos(title, 30, 20);

    make_decor(parent, 20, 50, 760, 1, COLOR_GREY);

    /* Two-column layout for parameters */
    static const char *names[] = {
        "RPM",            "Speed",
        "Coolant Temp",   "Intake Temp",
        "Battery",        "Throttle",
        "MAP",            "Timing Advance",
        "Fuel Trim (ST)", "Baro Pressure",
    };

    lv_coord_t start_y = 65;
    lv_coord_t row_h = 34;
    lv_coord_t col1_name_x = 30;
    lv_coord_t col1_val_x = 200;
    lv_coord_t col2_name_x = 420;
    lv_coord_t col2_val_x = 600;

    for (int i = 0; i < 10; i++) {
        int col = i % 2;
        int row = i / 2;
        lv_coord_t nx = col ? col2_name_x : col1_name_x;
        lv_coord_t vx = col ? col2_val_x : col1_val_x;
        lv_coord_t y = start_y + row * row_h;

        lv_obj_t *name = lv_label_create(parent);
        lv_label_set_text(name, names[i]);
        lv_obj_set_style_text_font(name, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(name, COLOR_GREY, 0);
        lv_obj_set_pos(name, nx, y);

        info_labels[i] = lv_label_create(parent);
        lv_label_set_text(info_labels[i], "---");
        lv_obj_set_style_text_font(info_labels[i], &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(info_labels[i], lv_color_white(), 0);
        lv_obj_set_pos(info_labels[i], vx, y);
    }

    make_decor(parent, 20, start_y + 5 * row_h + 5, 760, 1, COLOR_GREY);

    /* ECU status at bottom */
    info_conn = lv_label_create(parent);
    lv_label_set_text(info_conn, "ECU: ---");
    lv_obj_set_style_text_font(info_conn, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(info_conn, COLOR_AMBER, 0);
    lv_obj_set_pos(info_conn, 30, start_y + 5 * row_h + 15);
}

void ui_page_info_update(const vehicle_state_t *state)
{
    char buf[32];

    if (!state->ecu_connected) {
        if (info_first || info_prev.ecu_connected) {
            for (int i = 0; i < 10; i++)
                lv_label_set_text(info_labels[i], "---");
            lv_label_set_text(info_conn, "ECU: OFFLINE");
            lv_obj_set_style_text_color(info_conn, COLOR_RED, 0);
        }
        info_prev = *state;
        info_first = false;
        return;
    }

    if (info_first || !info_prev.ecu_connected) {
        lv_label_set_text(info_conn, "ECU: ONLINE");
        lv_obj_set_style_text_color(info_conn, COLOR_AMBER, 0);
    }

    /* 0: RPM */
    if (info_first || state->rpm != info_prev.rpm) {
        lv_snprintf(buf, sizeof(buf), "%d", state->rpm);
        lv_label_set_text(info_labels[0], buf);
    }
    /* 1: Speed */
    if (info_first || state->speed_kmh != info_prev.speed_kmh) {
        lv_snprintf(buf, sizeof(buf), "%d km/h", state->speed_kmh);
        lv_label_set_text(info_labels[1], buf);
    }
    /* 2: Coolant */
    if (info_first || state->coolant_temp != info_prev.coolant_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->coolant_temp);
        lv_label_set_text(info_labels[2], buf);
        lv_obj_set_style_text_color(info_labels[2], coolant_color(state->coolant_temp), 0);
    }
    /* 3: Intake */
    if (info_first || state->intake_temp != info_prev.intake_temp) {
        lv_snprintf(buf, sizeof(buf), "%d C", state->intake_temp);
        lv_label_set_text(info_labels[3], buf);
    }
    /* 4: Battery */
    if (info_first || (int)(state->battery_volt * 10) != (int)(info_prev.battery_volt * 10)) {
        int vi = (int)state->battery_volt;
        int vf = (int)(state->battery_volt * 10) % 10;
        if (vf < 0) vf = -vf;
        lv_snprintf(buf, sizeof(buf), "%d.%dV", vi, vf);
        lv_label_set_text(info_labels[4], buf);
    }
    /* 5: Throttle */
    if (info_first || state->throttle_pct != info_prev.throttle_pct) {
        lv_snprintf(buf, sizeof(buf), "%d%%", state->throttle_pct);
        lv_label_set_text(info_labels[5], buf);
    }
    /* 6: MAP */
    if (info_first || state->map_kpa != info_prev.map_kpa) {
        lv_snprintf(buf, sizeof(buf), "%d kPa", state->map_kpa);
        lv_label_set_text(info_labels[6], buf);
    }
    /* 7: Timing Advance */
    if (info_first || state->timing_advance != info_prev.timing_advance) {
        float ta = state->timing_advance;
        bool neg = ta < 0;
        if (neg) ta = -ta;
        int ti = (int)ta;
        int tf = (int)(ta * 10) % 10;
        lv_snprintf(buf, sizeof(buf), "%s%d.%d BTDC", neg ? "-" : "", ti, tf);
        lv_label_set_text(info_labels[7], buf);
    }
    /* 8: Short Fuel Trim */
    if (info_first || state->fuel_trim_short != info_prev.fuel_trim_short) {
        float ft = state->fuel_trim_short;
        bool neg = ft < 0;
        if (neg) ft = -ft;
        int fi = (int)ft;
        int ff = (int)(ft * 10) % 10;
        lv_snprintf(buf, sizeof(buf), "%s%d.%d%%", neg ? "-" : "+", fi, ff);
        lv_label_set_text(info_labels[8], buf);
    }
    /* 9: Baro Pressure */
    if (info_first || state->baro_kpa != info_prev.baro_kpa) {
        lv_snprintf(buf, sizeof(buf), "%d kPa", state->baro_kpa);
        lv_label_set_text(info_labels[9], buf);
    }

    info_prev = *state;
    info_first = false;
}
