# Real-Time QR Code Scanner (ESP32-S3 + GC2145 + ESP-WHO `who_qrcode`)

## 1. Project Overview
This project implements a headless (no external LCD) real-time QR code scanner on an **ESP32-S3-WROOM-1-N16R8** using the **GC2145** DVP camera and the QR recognition pipeline (`quirc` + `esp-dl` `ImageTransformer`) from Espressif's **ESP-WHO** (`who_qrcode`).

Decoded QR payloads are:
- Logged over **UART** with SNTP-synchronized timestamps.
- Published to a configurable **MQTT** topic using the ESP-IDF MQTT client.
- Filtered by a configurable **duplicate debounce** window (default: 3 seconds).
- Benchmarked in real time for **per-frame decode time (ms)** and **`who_qrcode` task CPU load (%)**.
- Optionally previewed in a web browser at `http://<ESP32_IP>/` for framing QR codes without an LCD.

---

## 2. Hardware Specifications
- **Board:** Robodo ESP32-S3 CAM Development Board (BE03344)
- **Module:** ESP32-S3-WROOM-1-N16R8
- **Flash:** 16 MB (QIO @ 80 MHz)
- **PSRAM:** 8 MB Octal PSRAM (@ 80 MHz)
- **Camera:** GC2145 (DVP parallel interface, QVGA 320×240 RGB565, 3× PSRAM framebuffers)

---

## 3. Camera Pin Mapping (GC2145 DVP)

| Camera Signal | ESP32-S3 GPIO |
| :--- | :--- |
| SIOD (SDA) | GPIO 4 |
| SIOC (SCL) | GPIO 5 |
| VSYNC | GPIO 6 |
| HREF | GPIO 7 |
| Y9 (D7) | GPIO 16 |
| Y8 (D6) | GPIO 17 |
| Y7 (D5) | GPIO 18 |
| Y6 (D4) | GPIO 12 |
| Y5 (D3) | GPIO 10 |
| Y4 (D2) | GPIO 8 |
| Y3 (D1) | GPIO 9 |
| Y2 (D0) | GPIO 11 |
| XCLK | GPIO 15 |
| PCLK | GPIO 13 |

---

## 4. Development Environment Setup
- **IDE:** Visual Studio Code with **PlatformIO**
- **Platform:** `espressif32@6.12.0`
- **Framework:** `espidf` (**ESP-IDF 5.5.0**)
- **Language:** Embedded C + C++ (`esp-dl` / `who_qrcode` wrapper)
- **RTOS:** FreeRTOS (`cam_capture` on Core 0, `who_qrcode` on Core 1, `qr_publish` on Core 0, `perf_mon` on Core 0)
- **Managed Components (`src/idf_component.yml`):** `espressif/esp32-camera`, `espressif/quirc`, `espressif/esp-dl`

---

## 5. PlatformIO Build Instructions
1. Open `QR_scanner` in VS Code with PlatformIO.
2. Verify `platformio.ini` uses `platform = espressif32@6.12.0`, `framework = espidf`, and `board_build.partitions = partitions.csv`.
3. Build the firmware:
   ```powershell
   pio run
   ```

---

## 6. Upload Instructions
1. Connect the ESP32-S3 board via USB and confirm the COM port (e.g. `COM3`).
2. Upload and open the Serial Monitor (`115200` baud):
   ```powershell
   pio run -t upload --upload-port COM3
   pio device monitor -b 115200 -p COM3
   ```

---

## 7. Wi-Fi Configuration
All network settings are configured via ESP-IDF `menuconfig` (never hardcoded in C source):
1. Run:
   ```powershell
   pio run -t menuconfig
   ```
2. Navigate to **`QR Scanner Configuration`**.
3. Set **`Wi-Fi SSID`** (must be a **2.4 GHz** network) and **`Wi-Fi Password`**.
4. Save (`S`) and quit (`Q`).

---

## 8. MQTT Broker Configuration
In `pio run -t menuconfig` → **`QR Scanner Configuration`**:
- Set **`MQTT Broker URI`** (for example: `mqtt://broker.hivemq.com` or `mqtt://192.168.1.100`).

---

## 9. MQTT Topic Configuration
In `pio run -t menuconfig` → **`QR Scanner Configuration`**:
- Set **`MQTT Publish Topic`** (for example: `esp32/qr/kowsy/result`).

---

## 10. MQTT Subscriber Setup
1. Open **MQTT Explorer** (https://mqtt-explorer.com/).
2. Create a connection to your configured broker (e.g. `broker.hivemq.com`, port `1883`, TLS off).
3. Click **ADVANCED** and subscribe to your exact configured topic (e.g. `esp32/qr/kowsy/result`).
4. Click **CONNECT** and watch incoming QR payloads appear in real time.

---

## 11. UART Output Examples
```text
I (2191) net_mqtt: Wi-Fi connected, IP: 10.59.209.121
I (2191) net_mqtt: Camera preview URL: http://10.59.209.121/
I (2193) net_mqtt: SNTP initialized (server: pool.ntp.org)
I (4844) net_mqtt: MQTT connected to mqtt://broker.hivemq.com (topic: esp32/qr/kowsy/result)
I (12345) qr_scanner: [2026-12-26 10:45:12] QR DETECTED (decode 45.20 ms): https://q.me-qr.com/ua4az53i
I (12360) qr_scanner: [2026-12-26 10:45:12] MQTT PUBLISHED -> topic 'esp32/qr/kowsy/result'
I (12600) qr_scanner: [2026-12-26 10:45:12] DUPLICATE SUPPRESSED (44.80 ms): https://q.me-qr.com/ua4az53i
I (16528) qr_scanner: PERF (5s): who_qrcode CPU=32.2% (avg=33.0%, max=33.6%) | frames=397, ok=1 | decode ms: last=23.81 min=21.66 avg=24.81 max=33.36 | WiFi=ON MQTT=ON
```

---

## 12. Debounce Explanation
In `src/main.c` (`qr_publish_task`), each decoded payload is compared against `last_payload` and `last_publish_us`:
- **Same QR within `CONFIG_QR_DEBOUNCE_SECONDS` (default 3 s):** Logged as `DUPLICATE SUPPRESSED` and not re-published to MQTT.
- **Same QR after 3 seconds:** Published again.
- **Different QR payload:** Published immediately without waiting.

---

## 13. Performance Measurement Methodology
- **Decode Time per Frame:** Measured inside `src/who_qrcode_task.cpp` using `esp_timer_get_time()` around `ImageTransformer` + `quirc` processing (excluding MQTT/network time), tracking last, min, max, and average in milliseconds.
- **CPU Load of `who_qrcode`:** Measured every 5 seconds in `perf_monitor_task` (`src/main.c`) using FreeRTOS `uxTaskGetSystemState()` (`CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS=y`), computing the exact delta runtime counter of `who_qrcode` over the 5-second interval.

---

## 14. QR Testing Methodology
Structured test tables for **URL**, **Plain text**, **Wi-Fi config**, and **Long text** across distances (`5–40 cm`), angles (`0°–45°`), and lighting (`Bright`, `Normal indoor`, `Low`) are maintained in [TEST_REPORT.md](TEST_REPORT.md).

---

## 15. Known Limitations
- **2.4 GHz Wi-Fi only:** ESP32-S3 does not support 5 GHz Wi-Fi hotspots.
- **QVGA (320×240) resolution:** Chosen for fast real-time `quirc` decoding (~22–50 ms); very dense/long QR codes may require closer framing.
- **Fixed-focus GC2145 lens:** Very close (`< 5 cm`) or distant (`> 40 cm`) QR codes may appear out of focus.
- **Browser preview:** Uses HTTP JPEG snapshots (`/jpg`) on demand; close the browser tab during normal operation to avoid extra Wi-Fi/JPEG load.
