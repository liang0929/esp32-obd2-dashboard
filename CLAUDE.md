# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

SYM DRG 七期數位儀表專案。透過 ESP32-S3 讀取 OBD2/CAN 數據，在 4.3 吋觸控螢幕上實現高更新率的賽車級儀表介面。

## Build Commands

```bash
idf.py build                 # 建置
idf.py flash                 # 燒錄
idf.py monitor               # 監控 serial output
idf.py build flash monitor   # 建置 + 燒錄 + 監控
idf.py fullclean             # 清除建置
idf.py menuconfig            # 互動式設定
```

需要先載入 ESP-IDF 環境：Windows 上使用 ESP-IDF PowerShell 或 `export.bat`。

## Hardware Platform

**開發板**：Waveshare ESP32-S3-Touch-LCD-4.3

| 規格 | 值 |
|------|-----|
| Target | ESP32-S3 |
| Flash | 8MB |
| PSRAM | 8MB OPI（Octal，80MHz） |
| LCD | 800x480 RGB565，pixel clock 12MHz |
| Touch | GT911 over I2C（SDA=8, SCL=9, 400kHz） |
| CAN TX | GPIO 20 |
| CAN RX | GPIO 19 |
| CAN 收發器 | 板載（SN65HVD230 或同級），白色 2/3-pin 插座（H/L） |

### CAN 接車端 OBD2

- CAN High → OBD2 Pin 6
- CAN Low → OBD2 Pin 14
- GND → OBD2 Pin 4 或 5（共地）
- 供電：DC-DC 降壓 12V→5V/3A，由機車鎖頭電供電

## CAN / OBD2 Protocol

- 協定：CAN 2.0B，500 kbps（DRG 七期標準）
- ESP-IDF 驅動：TWAI（`driver/twai.h`）

### OBD2 Mode 01 PIDs

車主實測確認 DRG 七期 ECU（京濱 KEIHIN 第四代噴射系統）可讀取以下數據：

| PID | 數據 | 解析 | 備註 |
|-----|------|------|------|
| 0x0C | 引擎轉速 (RPM) | `(A*256 + B) / 4` | 最高優先輪詢 |
| 0x05 | 冷卻液溫度（水溫） | `A - 40` (°C) | 原廠儀表無水溫顯示，最實用數據 |
| 0x42 | 電瓶電壓 | `(A*256 + B) / 1000` (V) | 正常範圍 10.0-15.0V |
| 0x11 | 節氣門開度 | `A * 100 / 255` (%) | |
| 0x0F | 進氣溫度 | `A - 40` (°C) | |
| 0x04 | 引擎負載 | `A * 100 / 255` (%) | |
| 0x0D | 車速 | `A` (km/h) | 儀表已有，優先級低 |

- Request CAN ID: `0x7DF`，格式 `[02, 01, PID, 00, 00, 00, 00, 00]`
- Response CAN ID: `0x7E8`，格式 `[bytes, 41, PID, A, B, ...]`
- 實作時應先送 PID `0x00`（`01 00`）掃描 ECU 支援的 PID bitmask，動態建立輪詢清單

### DRG 車端硬體備註

- 兩個水溫感測器：一個供 ECU 精確溫度，一個為儀表過熱警示開關（121°C 動作）
- 節溫器 82°C 開啟、95°C 全開
- SYM 官方有 SYM App（藍牙 OBD2），支援 EOBD 協定讀故障碼與油耗

## Architecture

目前為單檔案結構 `main/dashboard.c`（LCD + Touch + LVGL 初始化已完成）。

### 目標架構：雙核分工

- **Core 0**：CAN 數據接收與 OBD2 解析
- **Core 1**：LVGL UI 渲染

### UI 設計方向

- 渲染庫：LVGL v8.4
- 設計工具：建議使用 SquareLine Studio 佈局
- 使用 `lv_anim_t` 處理轉速指針平滑動畫，補足數據更新間隙，目標 60fps 體感

### 現有程式碼結構（`main/dashboard.c`）

- `lcd_init()` — RGB 並列介面 LCD 驅動（16-bit，PSRAM framebuffer）
- `touch_init()` — I2C GT911 觸控
- `lvgl_init()` — LVGL 顯示/輸入裝置/tick，雙緩衝區於 PSRAM
- `create_ui()` — UI 佈局（目前為 placeholder）
- `app_main()` — 初始化 → `lv_timer_handler()` 主迴圈（10ms）

## Dependencies

透過 ESP Component Registry 管理（`main/idf_component.yml`）：
- `lvgl/lvgl` ~8.4.0
- `espressif/esp_lcd_touch_gt911` ^1.0.0

ESP-IDF 版本：5.3.2
