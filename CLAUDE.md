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

車主實測確認 DRG 七期 ECU（京濱 KEIHIN 第四代噴射系統）支援以下 PID。
PID scan bitmask: `0x00` → `0xBC3EB011`, `0x20` → (含 0x21/0x33), `0x40` → (含 0x42/0x45/0x51/0x5D)。

- Request CAN ID: `0x7DF`，格式 `[02, 01, PID, 55, 55, 55, 55, 55]`（padding 0x55）
- Response CAN ID: `0x7E8`，格式 `[len, 41, PID, A, B, ...]`（padding 0xAA）
- ECU 上電後約 5-8 秒才開始回應 OBD2 request
- ECU 持續廣播 ID `0x12B` heartbeat（~10-20Hz），engine off 時額外出現 `0x50B`、`0x50C`

#### 目前輪詢中的 PID（dashboard UI 使用）

| PID | 數據 | 公式 | 單位 | 實測怠速值 | 備註 |
|-----|------|------|------|-----------|------|
| 0x0C | 引擎轉速 (RPM) | `(A×256 + B) / 4` | RPM | ~1750-1850 | 2x 頻率輪詢，最高優先 |
| 0x0D | 車速 | `A` | km/h | 0（靜止） | 行駛中才有數值 |
| 0x05 | 冷卻液溫度（水溫） | `A - 40` | °C | 60-80（暖機中） | 原廠儀表無水溫，最實用 |
| 0x0B | 進氣歧管壓力 (MAP) | `A` | kPa | 39-41 | 全油門接近 101 kPa |
| 0x42 | 電瓶電壓 | `(A×256 + B) / 1000` | V | 13.8-14.0 | 熄火後 12.3-12.5V |
| 0x11 | 節氣門開度 | `A × 100 / 255` | % | 8-9% | |
| 0x0F | 進氣溫度 | `A - 40` | °C | 30-35 | |

#### 已確認支援但未輪詢的 PID

| PID | 數據 | 公式 | 單位 | 實測值 | 備註 |
|-----|------|------|------|--------|------|
| 0x01 | 監控狀態 | A bit7=MIL, A bit0-6=DTC count | — | MIL=OFF, DTC=0 | 故障碼狀態 |
| 0x03 | 燃油系統狀態 | A: 狀態碼 | — | 0x00 | 未啟動時為 0 |
| 0x04 | 引擎負載 | `A × 100 / 255` | % | **永遠回 0** | ECU 支援但不回報實際值 |
| 0x06 | 短期燃油修正 B1 | `(A - 128) × 100 / 128` | % | 0% | 正值=偏稀加油，負值=偏濃減油 |
| 0x0E | 點火提前角 | `A / 2 - 64` | ° BTDC | 0°（未啟動） | 騎車時會隨轉速/負荷變化 |
| 0x13 | 含氧感知器位置 | A: bitmask | — | 0x01 | 1 顆 O2 sensor（Bank 1） |
| 0x14 | O2 感知器 1 電壓 | `A × 0.005` | V | 1.275V（未就緒） | B: fuel trim `(B-128)×100/128` % |
| 0x1C | OBD 標準 | A: 標準代碼 | — | 0x07 = EOBD | 歐規排放（七期） |
| 0x21 | MIL 亮起後行駛距離 | `A×256 + B` | km | 0 | 無故障碼時為 0 |
| 0x33 | 大氣壓力 | `A` | kPa | 101 | 海平面標準氣壓，跑山路會降 |
| 0x41 | 本次行程監控狀態 | A/B: bitmask | — | 0x00/0x04 | |
| 0x45 | 相對節氣門位置 | `A × 100 / 255` | % | 0.4% | |
| 0x51 | 燃料類型 | A: 類型碼 | — | 0x01 = Gasoline | 汽油 |
| 0x5D | 噴油正時 | `(A×256 + B) / 128 - 210` | ° | 0° | |

#### 水溫顏色邏輯

| 溫度範圍 | 顏色 | 說明 |
|---------|------|------|
| < 82°C | 藍色 | 暖機中 |
| 82-95°C | 白色 | 正常（節溫器開啟中） |
| 95-121°C | 橙色 | 節溫器全開 |
| ≥ 121°C | 紅色 + LED | 過熱警告 |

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
