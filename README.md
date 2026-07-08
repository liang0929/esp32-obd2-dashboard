# ESP32 OBD2 Dashboard

賽車數據記錄器的第一代實作——以 **SYM DRG** 為開發平台的車載即時儀表板。ESP32-S3 透過 OBD2/CAN 讀取 ECU 數據，在 4.3 吋觸控螢幕上以高更新率顯示。

## 功能特色

- **三種顯示模式**：街道（Street）、賽道（Track）、診斷（Diag）分頁式 UI
- **OBD2 PID 輪詢**：同步 request/response 架構，即時讀取轉速、水溫、節氣門等數據
- **CAN Sniffer**：原始 CAN 封包監聽，支援多鮑率自動掃描（診斷未知車款用）
- **Fake ECU 模式**：無實車環境下的開發測試模擬器
- **3D 列印外殼**：`case.stl` 可直接列印，配合車台安裝

## 硬體平台

| 元件 | 型號 |
|------|------|
| 主板 | Waveshare ESP32-S3-Touch-LCD-4.3（800×480 電容觸控） |
| CAN 收發器 | 板載 TWAI + 外接 transceiver |
| 測試車輛 | SYM DRG 七期（OBD2 over CAN） |

## 建置與燒錄

需要 ESP-IDF 環境（v5.x）：

```bash
idf.py build                 # 建置
idf.py flash monitor         # 燒錄 + 監控
idf.py menuconfig            # 互動式設定
```

## 專案結構

```
main/
├── dashboard.c        # 主程式與任務調度
├── obd2.c             # OBD2 PID 輪詢（sync request/response）
├── can_driver.c       # TWAI/CAN 驅動層
├── can_sniffer.c      # CAN 封包監聽
├── can_scan.c         # 多鮑率掃描
├── fake_ecu.c         # 模擬 ECU（開發用）
├── ui_gauge.c         # 儀表元件（LVGL）
├── ui_panels.c        # 街道/賽道/診斷分頁
├── hal_lcd.c          # LCD HAL
└── hal_touch.c        # 觸控 HAL
```

## Roadmap

長期目標是支援**多車款／多協定**的通用車載數據記錄平台：

- [ ] IMU + GPS 高頻數據採集
- [ ] G-force 與圈速計時
- [ ] 加減速紀錄與賽道數據視覺化

## License

MIT
