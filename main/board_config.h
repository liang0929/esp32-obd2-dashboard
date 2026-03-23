#pragma once

/* LCD 800x480 RGB */
#define LCD_H_RES 800
#define LCD_V_RES 480
#define LCD_PIXEL_CLOCK_HZ (12 * 1000 * 1000)

/* Waveshare ESP32-S3-Touch-LCD-4.3 pin map */
#define PIN_PCLK   7
#define PIN_VSYNC  3
#define PIN_HSYNC  46
#define PIN_DE     5

#define PIN_D0  14  /* B3 */
#define PIN_D1  38  /* B4 */
#define PIN_D2  18  /* B5 */
#define PIN_D3  17  /* B6 */
#define PIN_D4  10  /* B7 */
#define PIN_D5  39  /* G2 */
#define PIN_D6  0   /* G3 */
#define PIN_D7  45  /* G4 */
#define PIN_D8  48  /* G5 */
#define PIN_D9  47  /* G6 */
#define PIN_D10 21  /* G7 */
#define PIN_D11 1   /* R3 */
#define PIN_D12 2   /* R4 */
#define PIN_D13 42  /* R5 */
#define PIN_D14 41  /* R6 */
#define PIN_D15 40  /* R7 */

/* I2C for touch (GT911) */
#define I2C_PORT    0
#define PIN_I2C_SDA 8
#define PIN_I2C_SCL 9
#define I2C_FREQ_HZ 400000

/* CAN (TWAI) — via FSUSB42UMX mux, needs CH422G EXIO5=HIGH */
#define PIN_CAN_TX 20
#define PIN_CAN_RX 19

/* LVGL */
#define LVGL_TICK_MS   2
#define LVGL_BUF_LINES 100
