#include "can_sniffer.h"
#include "can_driver.h"
#include "board_config.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <inttypes.h>
#include <string.h>

static const char *TAG = "sniffer";

#define MAX_IDS 64
#define REPORT_INTERVAL_MS 3000

/* OBD2 constants */
#define OBD2_REQ_ID  0x7DF
#define OBD2_RESP_ID 0x7E8
#define OBD2_PAD     0x55

typedef struct {
    uint32_t id;
    uint8_t  last_data[8];
    uint8_t  min_data[8];
    uint8_t  max_data[8];
    uint8_t  changed_mask[8];
    uint32_t count;
    bool     active;
} can_id_entry_t;

static can_id_entry_t entries[MAX_IDS];
static int num_entries = 0;

static can_id_entry_t *find_or_create(uint32_t id)
{
    for (int i = 0; i < num_entries; i++) {
        if (entries[i].id == id) return &entries[i];
    }
    if (num_entries >= MAX_IDS) return NULL;

    can_id_entry_t *e = &entries[num_entries++];
    memset(e, 0, sizeof(*e));
    e->id = id;
    e->active = true;
    memset(e->min_data, 0xFF, 8);
    memset(e->max_data, 0x00, 8);
    return e;
}

static void update_entry(can_id_entry_t *e, const uint8_t *data, uint8_t dlc)
{
    for (int i = 0; i < dlc && i < 8; i++) {
        if (e->count > 0 && data[i] != e->last_data[i]) {
            e->changed_mask[i] = 1;
        }
        if (data[i] < e->min_data[i]) e->min_data[i] = data[i];
        if (data[i] > e->max_data[i]) e->max_data[i] = data[i];
        e->last_data[i] = data[i];
    }
    e->count++;
}

static int compare_entries(const void *a, const void *b)
{
    return (int)((const can_id_entry_t *)a)->id - (int)((const can_id_entry_t *)b)->id;
}

static void print_report(uint32_t elapsed_ms)
{
    if (num_entries == 0) {
        ESP_LOGW(TAG, "No CAN frames received");
        return;
    }

    qsort(entries, num_entries, sizeof(can_id_entry_t), compare_entries);

    ESP_LOGW(TAG, "");
    ESP_LOGW(TAG, "====== SNIFFER REPORT (%.1f sec, %d IDs) ======",
             elapsed_ms / 1000.0f, num_entries);

    for (int i = 0; i < num_entries; i++) {
        can_id_entry_t *e = &entries[i];
        float hz = (float)e->count / (elapsed_ms / 1000.0f);

        int any_changed = 0;
        for (int b = 0; b < 8; b++) {
            if (e->changed_mask[b]) any_changed = 1;
        }

        ESP_LOGW(TAG, "ID 0x%03"PRIX32" [%5"PRIu32"x %5.1fHz] [%02X %02X %02X %02X %02X %02X %02X %02X]%s",
                 e->id, e->count, hz,
                 e->last_data[0], e->last_data[1], e->last_data[2], e->last_data[3],
                 e->last_data[4], e->last_data[5], e->last_data[6], e->last_data[7],
                 any_changed ? " *" : "");

        if (any_changed) {
            ESP_LOGI(TAG, "  min=[%02X %02X %02X %02X %02X %02X %02X %02X]",
                     e->min_data[0], e->min_data[1], e->min_data[2], e->min_data[3],
                     e->min_data[4], e->min_data[5], e->min_data[6], e->min_data[7]);
            ESP_LOGI(TAG, "  max=[%02X %02X %02X %02X %02X %02X %02X %02X]",
                     e->max_data[0], e->max_data[1], e->max_data[2], e->max_data[3],
                     e->max_data[4], e->max_data[5], e->max_data[6], e->max_data[7]);
        }
    }
    ESP_LOGW(TAG, "================================================");
}

/* Drain any pending frames from RX queue */
static void drain_rx(void)
{
    twai_message_t msg;
    while (can_receive(&msg, 10)) {
        can_id_entry_t *e = find_or_create(msg.identifier);
        if (e) update_entry(e, msg.data, msg.data_length_code);
    }
}

/*
 * Send single OBD2 PID request and collect ALL responses for timeout_ms.
 * Logs every frame received (not just 0x7E8) so we can see what happens.
 */
static void obd2_probe(uint8_t pid, const char *name, uint32_t timeout_ms)
{
    uint8_t req[8] = {0x02, 0x01, pid, OBD2_PAD, OBD2_PAD, OBD2_PAD, OBD2_PAD, OBD2_PAD};

    drain_rx();

    ESP_LOGW(TAG, ">> OBD2 request: PID 0x%02X (%s) to 0x7DF", pid, name);

    if (!can_send(OBD2_REQ_ID, req, 8)) {
        ESP_LOGE(TAG, "   TX failed!");
        return;
    }

    uint32_t start = xTaskGetTickCount();
    int resp_count = 0;

    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(timeout_ms)) {
        twai_message_t msg;
        if (can_receive(&msg, 50)) {
            /* Track in sniffer */
            can_id_entry_t *e = find_or_create(msg.identifier);
            if (e) update_entry(e, msg.data, msg.data_length_code);

            /* Log response detail */
            const char *marker = "";
            if (msg.identifier == OBD2_RESP_ID) marker = " <<< OBD2 RESPONSE";
            else if (msg.identifier >= 0x7E8 && msg.identifier <= 0x7EF) marker = " <<< ECU response";

            ESP_LOGW(TAG, "   << id=0x%03"PRIX32" [%02X %02X %02X %02X %02X %02X %02X %02X]%s",
                     msg.identifier,
                     msg.data[0], msg.data[1], msg.data[2], msg.data[3],
                     msg.data[4], msg.data[5], msg.data[6], msg.data[7],
                     marker);

            resp_count++;

            /* If we got an OBD2 response, decode it */
            if (msg.identifier == OBD2_RESP_ID && msg.data[1] == 0x41 && msg.data[2] == pid) {
                uint8_t a = msg.data[3], b = msg.data[4];
                switch (pid) {
                case 0x00:
                    ESP_LOGW(TAG, "   Supported PIDs: 0x%02X%02X%02X%02X",
                             msg.data[3], msg.data[4], msg.data[5], msg.data[6]);
                    break;
                case 0x0C:
                    ESP_LOGW(TAG, "   RPM = %u", ((uint16_t)a * 256 + b) / 4);
                    break;
                case 0x0D:
                    ESP_LOGW(TAG, "   Speed = %u km/h", a);
                    break;
                case 0x05:
                    ESP_LOGW(TAG, "   Coolant = %d C", (int)a - 40);
                    break;
                case 0x42:
                    ESP_LOGW(TAG, "   Battery = %.2f V", (float)(a * 256 + b) / 1000.0f);
                    break;
                case 0x11:
                    ESP_LOGW(TAG, "   Throttle = %u%%", a * 100 / 255);
                    break;
                case 0x0F:
                    ESP_LOGW(TAG, "   Intake temp = %d C", (int)a - 40);
                    break;
                case 0x04:
                    ESP_LOGW(TAG, "   Engine load = %u%%", a * 100 / 255);
                    break;
                }
            }

            /* Check for ISO-TP first frame (multi-frame response) */
            if (msg.identifier == OBD2_RESP_ID && (msg.data[0] & 0xF0) == 0x10) {
                ESP_LOGW(TAG, "   ISO-TP First Frame detected! Sending Flow Control...");
                uint8_t fc[8] = {0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
                can_send(OBD2_REQ_ID, fc, 8);
            }
        }
    }

    if (resp_count == 0) {
        ESP_LOGE(TAG, "   No response (timeout %"PRIu32" ms)", timeout_ms);
    }
    ESP_LOGW(TAG, "");
}

void can_sniffer_task(void *arg)
{
    ESP_LOGW(TAG, "========================================");
    ESP_LOGW(TAG, "  CAN BUS SNIFFER + OBD2 PROBE");
    ESP_LOGW(TAG, "  500 kbps");
    ESP_LOGW(TAG, "========================================");

    vTaskDelay(pdMS_TO_TICKS(500));

    /* Pre-check: Sample CAN RX pin (GPIO19) BEFORE TWAI init to detect physical activity */
    ESP_LOGW(TAG, "");
    ESP_LOGW(TAG, "== Pre-check: CAN RX (GPIO%d) raw signal sampling ==", PIN_CAN_RX);
    {
        gpio_config_t rx_cfg = {
            .pin_bit_mask = (1ULL << PIN_CAN_RX),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&rx_cfg);
        vTaskDelay(pdMS_TO_TICKS(10));

        /* Fast sample: count transitions over 100ms */
        int transitions = 0;
        int last_level = gpio_get_level(PIN_CAN_RX);
        int high_count = 0, low_count = 0;
        int64_t start_us = esp_timer_get_time();
        while ((esp_timer_get_time() - start_us) < 100000) { /* 100ms */
            int level = gpio_get_level(PIN_CAN_RX);
            if (level != last_level) {
                transitions++;
                last_level = level;
            }
            if (level) high_count++; else low_count++;
        }

        ESP_LOGW(TAG, "  RX pin: transitions=%d, high=%d%%, idle_level=%d",
                 transitions,
                 (high_count * 100) / (high_count + low_count + 1),
                 gpio_get_level(PIN_CAN_RX));

        if (transitions == 0) {
            ESP_LOGE(TAG, "  NO activity on CAN RX! Check: cable connected? ECU powered? H/L swap?");
        } else if (transitions < 10) {
            ESP_LOGW(TAG, "  Very low activity — possible noise or intermittent connection");
        } else {
            ESP_LOGI(TAG, "  CAN RX active (%d transitions/100ms) — physical layer OK", transitions);
        }

        /* Reset GPIO so TWAI can take over */
        gpio_reset_pin(PIN_CAN_RX);
    }

    /* Phase 1: Listen-only mode (no ACK, no TX interference) */
    ESP_LOGW(TAG, "");
    ESP_LOGW(TAG, "== Phase 1: Passive listen 5 sec (LISTEN_ONLY mode) ==");

    if (!can_init_listen_only(500)) {
        ESP_LOGE(TAG, "CAN listen-only init failed");
        vTaskDelete(NULL);
        return;
    }

    uint32_t start_tick = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start_tick) < pdMS_TO_TICKS(5000)) {
        twai_message_t msg;
        if (can_receive(&msg, 100)) {
            can_id_entry_t *e = find_or_create(msg.identifier);
            if (e) update_entry(e, msg.data, msg.data_length_code);
        }
    }

    /* Log TWAI status after Phase 1 */
    twai_status_info_t phase1_status;
    if (twai_get_status_info(&phase1_status) == ESP_OK) {
        ESP_LOGW(TAG, "Phase 1 TWAI status: state=%d tx_err=%"PRId32" rx_err=%"PRId32" rx_miss=%"PRId32,
                 phase1_status.state, phase1_status.tx_error_counter,
                 phase1_status.rx_error_counter, phase1_status.rx_missed_count);
    }

    print_report(5000);

    /* Switch to NORMAL mode for OBD2 probing (need TX capability) */
    can_deinit();
    vTaskDelay(pdMS_TO_TICKS(100));

    if (!can_init_bitrate(500)) {
        ESP_LOGE(TAG, "CAN normal mode init failed");
        vTaskDelete(NULL);
        return;
    }

    /* Phase 2: OBD2 probe - test each PID */
    ESP_LOGW(TAG, "");
    ESP_LOGW(TAG, "== Phase 2: OBD2 single-PID probe (NORMAL mode) ==");
    ESP_LOGW(TAG, "");

    obd2_probe(0x00, "Supported PIDs", 1000);
    vTaskDelay(pdMS_TO_TICKS(200));

    obd2_probe(0x0C, "RPM", 500);
    vTaskDelay(pdMS_TO_TICKS(200));

    obd2_probe(0x0D, "Speed", 500);
    vTaskDelay(pdMS_TO_TICKS(200));

    obd2_probe(0x05, "Coolant temp", 500);
    vTaskDelay(pdMS_TO_TICKS(200));

    obd2_probe(0x42, "Battery voltage", 500);
    vTaskDelay(pdMS_TO_TICKS(200));

    obd2_probe(0x11, "Throttle", 500);
    vTaskDelay(pdMS_TO_TICKS(200));

    obd2_probe(0x0F, "Intake temp", 500);
    vTaskDelay(pdMS_TO_TICKS(200));

    obd2_probe(0x04, "Engine load", 500);

    /* Phase 3: Broadcast correlator — reverse-engineer 0x12B etc.
     *
     * Strategy:
     *   1. Poll RPM (0x0C) and Speed (0x0D) via OBD2 as ground truth
     *   2. Every broadcast frame (0x12B etc.) is captured with the current
     *      ground-truth RPM/Speed at that moment
     *   3. For each tracked CAN ID, record per-byte and per-word min/max
     *      alongside the RPM/Speed at those extremes
     *   4. Every 5s, print a correlation table so you can see:
     *      "byte[2] went 0x00→0xFF while RPM went 800→8500"
     *
     * How to use:
     *   1. Flash with CONFIG_DASHBOARD_CAN_SNIFFER=y
     *   2. Start engine, let it idle (~1800 RPM) for 10s
     *   3. Rev to ~4000 RPM, hold 5s, release. Repeat at ~6000, ~8000.
     *   4. If possible, ride briefly (speed > 0)
     *   5. Read the correlation report in serial monitor
     *   6. Look for bytes where byte_min/byte_max range correlates with
     *      RPM or Speed range — those are your candidates
     */
    ESP_LOGW(TAG, "");
    ESP_LOGW(TAG, "== Phase 3: Broadcast correlator ==");
    ESP_LOGW(TAG, "  Rev the engine at different RPMs and watch the report.");
    ESP_LOGW(TAG, "  Ride briefly if possible to test speed correlation.");

    /* Ground truth from OBD2 */
    static uint16_t gt_rpm = 0;
    static uint8_t  gt_speed = 0;

    /* Per-byte correlation tracking for broadcast IDs */
    #define CORR_MAX_IDS 8
    typedef struct {
        uint32_t id;
        uint32_t count;
        bool     active;
        /* Per byte: value at min/max RPM */
        uint8_t  data_at_min_rpm[8];  /* byte values when RPM was lowest */
        uint8_t  data_at_max_rpm[8];  /* byte values when RPM was highest */
        uint16_t rpm_when_byte_min[8]; /* RPM when this byte had its min value */
        uint16_t rpm_when_byte_max[8]; /* RPM when this byte had its max value */
        uint8_t  byte_min[8];
        uint8_t  byte_max[8];
        /* Per 16-bit word (big-endian): [0:1], [1:2], [2:3], ... [6:7] */
        uint16_t word_min[7];
        uint16_t word_max[7];
        uint16_t rpm_at_word_min[7];
        uint16_t rpm_at_word_max[7];
        /* Last seen data */
        uint8_t  last_data[8];
        /* Ground truth at extremes */
        uint16_t min_rpm_seen;    /* lowest gt_rpm when this ID was received */
        uint16_t max_rpm_seen;    /* highest gt_rpm when this ID was received */
        uint8_t  min_speed_seen;
        uint8_t  max_speed_seen;
    } corr_entry_t;

    static corr_entry_t corr[CORR_MAX_IDS];
    int corr_count = 0;
    memset(corr, 0, sizeof(corr));

    /* Reset sniffer stats too */
    num_entries = 0;
    memset(entries, 0, sizeof(entries));

    start_tick = xTaskGetTickCount();
    uint32_t last_report = start_tick;
    uint32_t last_obd2 = start_tick;
    /* Only poll RPM and Speed — we want max ground truth update rate */
    static const uint8_t poll_pids[] = {0x0C, 0x0D};
    int poll_idx = 0;
    uint32_t corr_sample_count = 0;

    while (1) {
        twai_message_t msg;
        if (can_receive(&msg, 50)) {
            /* Track in sniffer as before */
            can_id_entry_t *e = find_or_create(msg.identifier);
            if (e) update_entry(e, msg.data, msg.data_length_code);

            /* Decode OBD2 ground truth */
            if (msg.identifier == OBD2_RESP_ID && msg.data[1] == 0x41) {
                uint8_t pid = msg.data[2], a = msg.data[3], b = msg.data[4];
                if (pid == 0x0C) {
                    gt_rpm = ((uint16_t)a * 256 + b) / 4;
                    ESP_LOGI(TAG, "GT RPM=%u", gt_rpm);
                } else if (pid == 0x0D) {
                    gt_speed = a;
                    ESP_LOGI(TAG, "GT Speed=%u", gt_speed);
                }
            }

            /* Handle ISO-TP first frame */
            if (msg.identifier == OBD2_RESP_ID && (msg.data[0] & 0xF0) == 0x10) {
                uint8_t fc[8] = {0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
                can_send(OBD2_REQ_ID, fc, 8);
            }

            /* Correlate broadcast frames (non-OBD2 IDs) */
            if (msg.identifier != OBD2_RESP_ID && msg.identifier != OBD2_REQ_ID && gt_rpm > 0) {
                /* Find or create corr entry */
                corr_entry_t *c = NULL;
                for (int ci = 0; ci < corr_count; ci++) {
                    if (corr[ci].id == msg.identifier) { c = &corr[ci]; break; }
                }
                if (!c && corr_count < CORR_MAX_IDS) {
                    c = &corr[corr_count++];
                    memset(c, 0, sizeof(*c));
                    c->id = msg.identifier;
                    c->active = true;
                    c->min_rpm_seen = 0xFFFF;
                    c->max_rpm_seen = 0;
                    c->min_speed_seen = 0xFF;
                    c->max_speed_seen = 0;
                    memset(c->byte_min, 0xFF, 8);
                    memset(c->byte_max, 0x00, 8);
                    for (int w = 0; w < 7; w++) {
                        c->word_min[w] = 0xFFFF;
                        c->word_max[w] = 0;
                        c->rpm_at_word_min[w] = 0;
                        c->rpm_at_word_max[w] = 0;
                    }
                    memset(c->rpm_when_byte_min, 0, sizeof(c->rpm_when_byte_min));
                    memset(c->rpm_when_byte_max, 0, sizeof(c->rpm_when_byte_max));
                }

                if (c) {
                    c->count++;
                    memcpy(c->last_data, msg.data, 8);

                    /* Track RPM/Speed extremes for this CAN ID */
                    if (gt_rpm < c->min_rpm_seen) {
                        c->min_rpm_seen = gt_rpm;
                        memcpy(c->data_at_min_rpm, msg.data, 8);
                    }
                    if (gt_rpm > c->max_rpm_seen) {
                        c->max_rpm_seen = gt_rpm;
                        memcpy(c->data_at_max_rpm, msg.data, 8);
                    }
                    if (gt_speed < c->min_speed_seen) c->min_speed_seen = gt_speed;
                    if (gt_speed > c->max_speed_seen) c->max_speed_seen = gt_speed;

                    /* Per-byte tracking */
                    for (int bi = 0; bi < 8; bi++) {
                        uint8_t val = msg.data[bi];
                        if (val < c->byte_min[bi]) {
                            c->byte_min[bi] = val;
                            c->rpm_when_byte_min[bi] = gt_rpm;
                        }
                        if (val > c->byte_max[bi]) {
                            c->byte_max[bi] = val;
                            c->rpm_when_byte_max[bi] = gt_rpm;
                        }
                    }

                    /* Per 16-bit word (big-endian) tracking */
                    for (int wi = 0; wi < 7; wi++) {
                        uint16_t word = ((uint16_t)msg.data[wi] << 8) | msg.data[wi + 1];
                        if (word < c->word_min[wi]) {
                            c->word_min[wi] = word;
                            c->rpm_at_word_min[wi] = gt_rpm;
                        }
                        if (word > c->word_max[wi]) {
                            c->word_max[wi] = word;
                            c->rpm_at_word_max[wi] = gt_rpm;
                        }
                    }
                }
                corr_sample_count++;
            }
        }

        uint32_t now = xTaskGetTickCount();

        /* Send OBD2 request every 150ms */
        if ((now - last_obd2) >= pdMS_TO_TICKS(150)) {
            uint8_t pid = poll_pids[poll_idx];
            uint8_t req[8] = {0x02, 0x01, pid, OBD2_PAD, OBD2_PAD, OBD2_PAD, OBD2_PAD, OBD2_PAD};
            can_send(OBD2_REQ_ID, req, 8);
            poll_idx = (poll_idx + 1) % (sizeof(poll_pids) / sizeof(poll_pids[0]));
            last_obd2 = now;
        }

        /* Print correlation report every 5 seconds */
        if ((now - last_report) >= pdMS_TO_TICKS(5000)) {
            uint32_t elapsed = (now - start_tick) * portTICK_PERIOD_MS;

            /* TWAI status */
            twai_status_info_t status;
            if (twai_get_status_info(&status) == ESP_OK) {
                const char *state_str = "UNKNOWN";
                switch (status.state) {
                case TWAI_STATE_STOPPED:   state_str = "STOPPED"; break;
                case TWAI_STATE_RUNNING:   state_str = "RUNNING"; break;
                case TWAI_STATE_BUS_OFF:   state_str = "BUS_OFF"; break;
                case TWAI_STATE_RECOVERING: state_str = "RECOVERING"; break;
                }
                ESP_LOGW(TAG, "TWAI: state=%s tx_err=%"PRId32" rx_err=%"PRId32" rx_miss=%"PRId32,
                         state_str, status.tx_error_counter, status.rx_error_counter,
                         status.rx_missed_count);

                if (status.state == TWAI_STATE_BUS_OFF) {
                    ESP_LOGW(TAG, "Initiating bus-off recovery...");
                    twai_initiate_recovery();
                    vTaskDelay(pdMS_TO_TICKS(200));
                    twai_start();
                }
            }

            /* Standard sniffer report */
            print_report(elapsed);

            /* Correlation report */
            ESP_LOGW(TAG, "");
            ESP_LOGW(TAG, "====== CORRELATION REPORT (GT RPM=%u Speed=%u, %"PRIu32" samples) ======",
                     gt_rpm, gt_speed, corr_sample_count);

            for (int ci = 0; ci < corr_count; ci++) {
                corr_entry_t *c = &corr[ci];
                float hz = (float)c->count / (elapsed / 1000.0f);
                ESP_LOGW(TAG, "");
                ESP_LOGW(TAG, "--- ID 0x%03"PRIX32" (%"PRIu32"x, %.1fHz) RPM range: %u-%u, Speed range: %u-%u ---",
                         c->id, c->count, hz,
                         c->min_rpm_seen, c->max_rpm_seen,
                         c->min_speed_seen, c->max_speed_seen);

                /* Show data snapshot at min RPM vs max RPM */
                ESP_LOGW(TAG, "  @RPM_min(%4u): [%02X %02X %02X %02X %02X %02X %02X %02X]",
                         c->min_rpm_seen,
                         c->data_at_min_rpm[0], c->data_at_min_rpm[1],
                         c->data_at_min_rpm[2], c->data_at_min_rpm[3],
                         c->data_at_min_rpm[4], c->data_at_min_rpm[5],
                         c->data_at_min_rpm[6], c->data_at_min_rpm[7]);
                ESP_LOGW(TAG, "  @RPM_max(%4u): [%02X %02X %02X %02X %02X %02X %02X %02X]",
                         c->max_rpm_seen,
                         c->data_at_max_rpm[0], c->data_at_max_rpm[1],
                         c->data_at_max_rpm[2], c->data_at_max_rpm[3],
                         c->data_at_max_rpm[4], c->data_at_max_rpm[5],
                         c->data_at_max_rpm[6], c->data_at_max_rpm[7]);

                /* Per-byte analysis */
                ESP_LOGW(TAG, "  Per-byte (value range → RPM at extremes):");
                for (int bi = 0; bi < 8; bi++) {
                    uint8_t range = c->byte_max[bi] - c->byte_min[bi];
                    if (range == 0) continue;  /* Skip constant bytes */

                    /* Flag bytes that strongly correlate with RPM:
                     * byte range is large AND RPM range is large AND
                     * byte_min was seen at low RPM, byte_max at high RPM (or vice versa) */
                    const char *hint = "";
                    uint16_t rpm_range = c->max_rpm_seen - c->min_rpm_seen;
                    if (rpm_range > 500 && range > 30) {
                        /* Check if byte increases with RPM (positive correlation) */
                        if (c->rpm_when_byte_max[bi] > c->rpm_when_byte_min[bi] + rpm_range / 3)
                            hint = " <<< RPM+ candidate!";
                        /* Check if byte decreases with RPM (negative correlation) */
                        else if (c->rpm_when_byte_min[bi] > c->rpm_when_byte_max[bi] + rpm_range / 3)
                            hint = " <<< RPM- candidate!";
                    }

                    ESP_LOGW(TAG, "    [%d] 0x%02X-0x%02X (range %3u)  RPM@min=%4u RPM@max=%4u%s",
                             bi, c->byte_min[bi], c->byte_max[bi], range,
                             c->rpm_when_byte_min[bi], c->rpm_when_byte_max[bi],
                             hint);
                }

                /* Per 16-bit word analysis (for multi-byte values like RPM) */
                ESP_LOGW(TAG, "  Per-word BE (16-bit value range → RPM at extremes):");
                for (int wi = 0; wi < 7; wi++) {
                    uint16_t wrange = c->word_max[wi] - c->word_min[wi];
                    if (wrange < 100) continue;  /* Skip small ranges */

                    const char *hint = "";
                    uint16_t rpm_range = c->max_rpm_seen - c->min_rpm_seen;
                    if (rpm_range > 500 && wrange > 500) {
                        if (c->rpm_at_word_max[wi] > c->rpm_at_word_min[wi] + rpm_range / 3)
                            hint = " <<< RPM+ candidate!";
                        else if (c->rpm_at_word_min[wi] > c->rpm_at_word_max[wi] + rpm_range / 3)
                            hint = " <<< RPM- candidate!";
                    }

                    ESP_LOGW(TAG, "    [%d:%d] 0x%04X-0x%04X (range %5u)  RPM@min=%4u RPM@max=%4u%s",
                             wi, wi + 1, c->word_min[wi], c->word_max[wi], wrange,
                             c->rpm_at_word_min[wi], c->rpm_at_word_max[wi],
                             hint);
                }
            }
            ESP_LOGW(TAG, "=======================================================");

            last_report = now;
        }
    }
}
