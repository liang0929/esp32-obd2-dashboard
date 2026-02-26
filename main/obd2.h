#pragma once

#include <stdint.h>

/* OBD2 Mode 01 PIDs */
#define OBD2_PID_SUPPORTED_01_20  0x00
#define OBD2_PID_ENGINE_LOAD      0x04
#define OBD2_PID_COOLANT_TEMP     0x05
#define OBD2_PID_RPM              0x0C
#define OBD2_PID_SPEED            0x0D
#define OBD2_PID_INTAKE_TEMP      0x0F
#define OBD2_PID_THROTTLE         0x11
#define OBD2_PID_BATTERY_VOLTAGE  0x42

#define OBD2_REQUEST_ID   0x7DF
#define OBD2_RESPONSE_ID  0x7E8

void obd2_scan_supported_pids(void);
void obd2_request_pid(uint8_t pid);
void obd2_process_response(const uint8_t *data, uint8_t len);
void can_obd2_task(void *arg);
