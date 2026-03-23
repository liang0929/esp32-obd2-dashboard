#pragma once

#include <stdint.h>

/* OBD2 Mode 01 PIDs — DRG 七期 Keihin ECU confirmed */
#define OBD2_PID_SUPPORTED_01_20  0x00
#define OBD2_PID_ENGINE_LOAD      0x04  /* ECU supports but always returns 0 */
#define OBD2_PID_COOLANT_TEMP     0x05
#define OBD2_PID_MAP              0x0B  /* Intake manifold absolute pressure (kPa) */
#define OBD2_PID_RPM              0x0C
#define OBD2_PID_SPEED            0x0D
#define OBD2_PID_FUEL_TRIM_SHORT  0x06  /* Short-term fuel trim Bank 1 */
#define OBD2_PID_TIMING_ADVANCE   0x0E  /* Timing advance (degrees before TDC) */
#define OBD2_PID_INTAKE_TEMP      0x0F
#define OBD2_PID_THROTTLE         0x11
#define OBD2_PID_BARO_PRESSURE    0x33  /* Barometric pressure (kPa) */
#define OBD2_PID_BATTERY_VOLTAGE  0x42

/* CAN IDs */
#define OBD2_REQUEST_ID   0x7DF
#define OBD2_RESPONSE_ID  0x7E8

void obd2_scan_supported_pids(void);
void can_obd2_task(void *arg);
