#include "obd2.h"
#include "can_driver.h"
#include "vehicle_state.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <inttypes.h>

static const char *TAG = "obd2";

static int fail_count = 0;
#define MAX_FAIL_COUNT 5

/* Standard OBD2 padding byte (ISO 15765) */
#define OBD2_PAD 0x55

/*
 * Adaptive timeout: starts at 50ms, adjusts based on measured ECU response time.
 * DRG ECU typically responds within 5-15ms.
 */
static uint32_t adaptive_timeout_ms = 50;
#define TIMEOUT_MIN_MS   20
#define TIMEOUT_MAX_MS   200
#define TIMEOUT_MARGIN   3  /* timeout = avg_response_time * TIMEOUT_MARGIN */

static uint32_t response_time_avg_us = 10000;  /* start with 10ms estimate */

static void update_adaptive_timeout(uint32_t response_us)
{
    /* Exponential moving average: new = 0.25 * sample + 0.75 * old */
    response_time_avg_us = (response_us + 3 * response_time_avg_us) / 4;

    uint32_t new_timeout = (response_time_avg_us * TIMEOUT_MARGIN) / 1000;
    if (new_timeout < TIMEOUT_MIN_MS) new_timeout = TIMEOUT_MIN_MS;
    if (new_timeout > TIMEOUT_MAX_MS) new_timeout = TIMEOUT_MAX_MS;
    adaptive_timeout_ms = new_timeout;
}

/*
 * Send single-PID OBD2 Mode 01 request and receive single-frame response.
 * Uses adaptive timeout based on measured ECU response time.
 *
 * Returns true on success, fills a/b with response data bytes.
 */
static bool obd2_request_pid(uint8_t pid, uint8_t *a, uint8_t *b)
{
    uint8_t req[8] = {0x02, 0x01, pid, OBD2_PAD, OBD2_PAD, OBD2_PAD, OBD2_PAD, OBD2_PAD};

    /* Drain any pending RX frames (e.g. 0x12B heartbeats) */
    twai_message_t msg;
    while (can_receive(&msg, 0)) {}

    if (!can_send(OBD2_REQUEST_ID, req, 8)) {
        return false;
    }

    /* Poll with adaptive timeout — skip non-OBD2 frames */
    uint32_t start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(adaptive_timeout_ms)) {
        if (!can_receive(&msg, 5)) {
            continue;
        }
        if (msg.identifier != OBD2_RESPONSE_ID) {
            continue;  /* skip 0x12B heartbeat etc. */
        }
        if (msg.data[1] == 0x41 && msg.data[2] == pid) {
            *a = msg.data[3];
            *b = msg.data[4];
            /* Measure response time and adapt */
            uint32_t elapsed_ms = (xTaskGetTickCount() - start) * portTICK_PERIOD_MS;
            update_adaptive_timeout(elapsed_ms * 1000);
            return true;
        }
    }
    return false;
}

/* ---- PID scan ---- */

/* Known PID names for logging */
static const char *pid_name(uint8_t pid)
{
    switch (pid) {
    case 0x01: return "Monitor status (DTC count/MIL)";
    case 0x03: return "Fuel system status";
    case 0x04: return "Engine load (always 0 on DRG)";
    case 0x05: return "Coolant temp";
    case 0x06: return "Short fuel trim B1";
    case 0x07: return "Long fuel trim B1";
    case 0x0B: return "MAP (manifold pressure)";
    case 0x0C: return "RPM";
    case 0x0D: return "Speed";
    case 0x0E: return "Timing advance";
    case 0x0F: return "Intake temp";
    case 0x11: return "Throttle";
    case 0x13: return "O2 sensors present";
    case 0x14: return "O2 sensor 1 voltage";
    case 0x15: return "O2 sensor 2 voltage";
    case 0x1C: return "OBD standard";
    case 0x20: return "PIDs supported [21-40]";
    case 0x21: return "Distance with MIL on";
    case 0x2F: return "Fuel tank level";
    case 0x31: return "Distance since codes cleared";
    case 0x33: return "Barometric pressure";
    case 0x40: return "PIDs supported [41-60]";
    case 0x42: return "Battery voltage";
    case 0x43: return "Absolute load";
    case 0x44: return "Commanded equiv ratio";
    case 0x45: return "Relative throttle";
    case 0x46: return "Ambient temp";
    case 0x60: return "PIDs supported [61-80]";
    default:   return "";
    }
}

/*
 * Scan one PID range bitmask (0x00, 0x20, 0x40, 0x60).
 * Returns bitmask on success, 0 on failure.
 * Also probes each unknown PID to show raw values.
 */
static uint32_t scan_pid_range(uint8_t base_pid)
{
    uint8_t a = 0, b = 0;
    twai_message_t msg;

    /* Drain pending frames */
    while (can_receive(&msg, 0)) {}

    uint8_t req[8] = {0x02, 0x01, base_pid, OBD2_PAD, OBD2_PAD, OBD2_PAD, OBD2_PAD, OBD2_PAD};
    if (!can_send(OBD2_REQUEST_ID, req, 8)) return 0;

    bool got = false;
    uint32_t start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(1000)) {
        if (!can_receive(&msg, 50)) continue;
        if (msg.identifier == OBD2_RESPONSE_ID && msg.data[1] == 0x41 && msg.data[2] == base_pid) {
            got = true;
            break;
        }
    }
    if (!got) return 0;

    uint32_t supported = ((uint32_t)msg.data[3] << 24) |
                         ((uint32_t)msg.data[4] << 16) |
                         ((uint32_t)msg.data[5] << 8)  |
                         (uint32_t)msg.data[6];

    ESP_LOGI(TAG, "PIDs 0x%02X-0x%02X bitmask: 0x%08lX",
             base_pid + 1, base_pid + 0x20, (unsigned long)supported);

    for (int i = 0; i < 32; i++) {
        if (supported & (1UL << (31 - i))) {
            uint8_t pid = base_pid + (uint8_t)(i + 1);
            ESP_LOGI(TAG, "  PID 0x%02X supported  %s", pid, pid_name(pid));
        }
    }

    return supported;
}

/*
 * Probe a single PID and log raw response bytes.
 */
static void probe_pid(uint8_t pid)
{
    uint8_t a = 0, b = 0;
    if (obd2_request_pid(pid, &a, &b)) {
        ESP_LOGW(TAG, "  >> PID 0x%02X = A:0x%02X B:0x%02X  %s", pid, a, b, pid_name(pid));
    } else {
        ESP_LOGW(TAG, "  >> PID 0x%02X = NO RESPONSE  %s", pid, pid_name(pid));
    }
    vTaskDelay(pdMS_TO_TICKS(50));
}

void obd2_scan_supported_pids(void)
{
    ESP_LOGI(TAG, "=== Full PID scan (waiting for ECU...) ===");

    /* ECU may need several seconds after power-on before responding.
     * Retry PID 0x00 scan up to 10 times with 1s delay. */
    uint32_t mask_00 = 0;
    for (int attempt = 0; attempt < 10; attempt++) {
        mask_00 = scan_pid_range(0x00);
        if (mask_00) break;
        ESP_LOGW(TAG, "  ECU not ready, retry %d/10...", attempt + 1);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    if (!mask_00) {
        ESP_LOGE(TAG, "ECU did not respond to PID scan after 10 retries");
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(100));

    uint32_t mask_20 = 0, mask_40 = 0;

    /* If PID 0x20 is supported (bit 0 of mask_00), scan next range */
    if (mask_00 & 0x01) {
        mask_20 = scan_pid_range(0x20);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    if (mask_20 & 0x01) {
        mask_40 = scan_pid_range(0x40);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    /* Probe all supported but un-polled PIDs to see their values */
    ESP_LOGI(TAG, "=== Probing individual PIDs ===");

    /* Range 0x01-0x20 */
    uint8_t probe_list_00[] = {0x01, 0x03, 0x06, 0x0E, 0x13, 0x14, 0x1C};
    for (int i = 0; i < sizeof(probe_list_00); i++) {
        uint8_t pid = probe_list_00[i];
        if (mask_00 & (1UL << (31 - (pid - 1)))) {
            probe_pid(pid);
        }
    }

    /* Range 0x21-0x40: probe all supported */
    if (mask_20) {
        for (int i = 0; i < 32; i++) {
            if (mask_20 & (1UL << (31 - i))) {
                uint8_t pid = 0x21 + (uint8_t)i;
                if (pid != 0x40) {  /* skip bitmask PID */
                    probe_pid(pid);
                }
            }
        }
    }

    /* Range 0x41-0x60: probe non-battery PIDs */
    if (mask_40) {
        for (int i = 0; i < 32; i++) {
            if (mask_40 & (1UL << (31 - i))) {
                uint8_t pid = 0x41 + (uint8_t)i;
                if (pid != 0x42 && pid != 0x60) {  /* skip battery (already polled) and bitmask */
                    probe_pid(pid);
                }
            }
        }
    }

    ESP_LOGI(TAG, "=== PID scan complete ===");
}

/* ---- Priority-based polling schedule ---- */

/*
 * RPM and Speed polled every group for responsive gauges.
 * Pattern: RPM → Speed → [other PID] → (repeat)
 * Each group = 3 slots × 100ms = 300ms per RPM/Speed update.
 *
 * Note: PID 0x04 (Engine load) removed — DRG ECU supports it but always returns 0.
 *       Replaced with PID 0x0B (MAP) which provides useful manifold pressure data.
 */
static const uint8_t poll_schedule[] = {
    OBD2_PID_RPM, OBD2_PID_SPEED, OBD2_PID_THROTTLE,
    OBD2_PID_RPM, OBD2_PID_SPEED, OBD2_PID_COOLANT_TEMP,
    OBD2_PID_RPM, OBD2_PID_SPEED, OBD2_PID_MAP,
    OBD2_PID_RPM, OBD2_PID_SPEED, OBD2_PID_BATTERY_VOLTAGE,
    OBD2_PID_RPM, OBD2_PID_SPEED, OBD2_PID_INTAKE_TEMP,
    OBD2_PID_RPM, OBD2_PID_SPEED, OBD2_PID_TIMING_ADVANCE,
    OBD2_PID_RPM, OBD2_PID_SPEED, OBD2_PID_FUEL_TRIM_SHORT,
    OBD2_PID_RPM, OBD2_PID_SPEED, OBD2_PID_BARO_PRESSURE,
};
#define POLL_SCHEDULE_LEN (sizeof(poll_schedule) / sizeof(poll_schedule[0]))

/* Apply single PID response to vehicle state (caller must hold mutex) */
static void apply_pid(uint8_t pid, uint8_t a, uint8_t b)
{
    switch (pid) {
    case OBD2_PID_RPM:
        g_vehicle_state.rpm = (uint16_t)(((uint16_t)a * 256 + b) / 4);
        break;
    case OBD2_PID_SPEED:
        g_vehicle_state.speed_kmh = a;
        break;
    case OBD2_PID_COOLANT_TEMP:
        g_vehicle_state.coolant_temp = (int16_t)(a - 40);
        break;
    case OBD2_PID_INTAKE_TEMP:
        g_vehicle_state.intake_temp = (int16_t)(a - 40);
        break;
    case OBD2_PID_THROTTLE:
        g_vehicle_state.throttle_pct = (uint8_t)(a * 100 / 255);
        break;
    case OBD2_PID_ENGINE_LOAD:
        g_vehicle_state.engine_load = (uint8_t)(a * 100 / 255);
        break;
    case OBD2_PID_MAP:
        g_vehicle_state.map_kpa = a;  /* 0-255 kPa */
        break;
    case OBD2_PID_BATTERY_VOLTAGE:
        g_vehicle_state.battery_volt = (float)(a * 256 + b) / 1000.0f;
        break;
    case OBD2_PID_TIMING_ADVANCE:
        g_vehicle_state.timing_advance = (float)a / 2.0f - 64.0f;
        break;
    case OBD2_PID_FUEL_TRIM_SHORT:
        g_vehicle_state.fuel_trim_short = ((float)a - 128.0f) * 100.0f / 128.0f;
        break;
    case OBD2_PID_BARO_PRESSURE:
        g_vehicle_state.baro_kpa = a;
        break;
    }
}

/* ---- Main task ---- */

/*
 * Minimum spacing between OBD2 requests.
 * ECU responds in ~10ms; 30ms spacing gives plenty of headroom
 * while achieving ~33 req/sec (vs old 10 req/sec with 100ms spacing).
 * This means RPM/Speed update at ~16Hz instead of ~3Hz.
 */
#define OBD2_REQUEST_SPACING_MS 30

void can_obd2_task(void *arg)
{
    ESP_LOGI(TAG, "CAN/OBD2 task started on core %d", xPortGetCoreID());

    if (!can_init()) {
        ESP_LOGE(TAG, "CAN init failed, task exiting");
        vTaskDelete(NULL);
        return;
    }

    vTaskDelay(pdMS_TO_TICKS(500));
    obd2_scan_supported_pids();

    int poll_idx = 0;
    TickType_t last_wake = xTaskGetTickCount();

    /* Log timing stats every 5 seconds */
    uint32_t req_count = 0;
    uint32_t ok_count = 0;
    TickType_t stats_start = last_wake;

    while (1) {
        /* If ECU disconnected, retry slowly */
        if (fail_count >= MAX_FAIL_COUNT) {
            if (xSemaphoreTake(g_vehicle_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                g_vehicle_state.ecu_connected = false;
                xSemaphoreGive(g_vehicle_mutex);
            }
            vTaskDelay(pdMS_TO_TICKS(2000));
            fail_count = MAX_FAIL_COUNT;
            last_wake = xTaskGetTickCount();
            continue;
        }

        uint8_t pid = poll_schedule[poll_idx];
        uint8_t a = 0, b = 0;
        req_count++;

        if (obd2_request_pid(pid, &a, &b)) {
            if (xSemaphoreTake(g_vehicle_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                apply_pid(pid, a, b);
                g_vehicle_state.ecu_connected = true;
                xSemaphoreGive(g_vehicle_mutex);
            }
            fail_count = 0;
            ok_count++;
        } else {
            fail_count++;
            ESP_LOGW(TAG, "PID 0x%02X FAIL (fail=%d/%d)", pid, fail_count, MAX_FAIL_COUNT);
        }

        poll_idx = (poll_idx + 1) % POLL_SCHEDULE_LEN;

        /* Periodic stats log */
        TickType_t now = xTaskGetTickCount();
        if ((now - stats_start) >= pdMS_TO_TICKS(5000)) {
            uint32_t elapsed_ms = (now - stats_start) * portTICK_PERIOD_MS;
            ESP_LOGI(TAG, "OBD2 stats: %"PRIu32" req in %"PRIu32"ms (%.1f req/s), "
                     "%"PRIu32" ok, timeout=%"PRIu32"ms, avg_resp=%"PRIu32"us",
                     req_count, elapsed_ms,
                     (float)req_count * 1000.0f / elapsed_ms,
                     ok_count, adaptive_timeout_ms, response_time_avg_us);
            req_count = 0;
            ok_count = 0;
            stats_start = now;
        }

        /* Fixed-rate spacing using vTaskDelayUntil for stable timing */
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(OBD2_REQUEST_SPACING_MS));
    }
}
