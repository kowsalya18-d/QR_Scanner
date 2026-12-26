# QR Scanner Hardware Test Report

## How to Run Each Test
1. Open the browser preview (`http://<ESP32_IP>/`) to confirm the QR code is framed inside the 320×240 view.
2. Open **PlatformIO Serial Monitor** (`115200` baud on `COM3`) and **MQTT Explorer** (`broker.hivemq.com`, topic `esp32/qr/kowsy/result`).
3. Present each QR payload at the specified **Distance**, **Angle**, and **Lighting** and calculate:

$$\text{Success Rate (\%)} = \frac{\text{Successful Decodes}}{\text{Total Attempts}} \times 100$$

---

## Test Payloads Used
1. **URL:** `https://q.me-qr.com/wi9tikdk`
2. **Plain text:** `Hello World`
3. **Wi-Fi config:** `WIFI:T:WPA;S:TestNetwork;P:TestPass123;;`
4. **Long text:** `ESP32-S3 Real-Time QR Code Scanner using ESP-WHO who_qrcode with GC2145 DVP camera, FreeRTOS tasks, SNTP timestamps, 3-second debounce, and MQTT publishing.`

---

## 1. Distance Test (Angle: 0°, Lighting: Normal indoor)

| Payload | Distance | Angle | Lighting | Attempts | Successful | Failed | Success Rate |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| URL | 5 cm | 0° | Normal indoor | 17 | 9 | 8 | 52.9% |
| URL | 10 cm | 0° | Normal indoor | 68 | 0 | 68 | 0.0% |
| URL | 30 cm | 0° | Normal indoor | 69 | 0 | 69 | 0.0% |
| Plain text | 5 cm | 0° | Normal indoor | 17 | 17 | 0 | 100.0% |
| Plain text | 10 cm | 0° | Normal indoor | 68 | 0 | 68 | 0.0% |
| Plain text | 30 cm | 0° | Normal indoor | 64 | 0 | 64 | 0.0% |
| Wi-Fi config | 5 cm | 0° | Normal indoor | 17 | 11 | 6 | 64.7% |
| Wi-Fi config | 10 cm | 0° | Normal indoor | 65 | 0 | 65 | 0.0% |
| Wi-Fi config | 30 cm | 0° | Normal indoor | 132 | 0 | 132 | 0.0% |
| Long text | 5 cm | 0° | Normal indoor | 17 | 17 | 0 | 100.0% |
| Long text | 10 cm | 0° | Normal indoor | 67 | 0 | 67 | 0.0% |
| Long text | 30 cm | 0° | Normal indoor | 68 | 0 | 68 | 0.0% |

---

## 2. Angle Test (Lighting: Normal indoor / Low)

| Payload | Distance | Angle | Lighting | Attempts | Successful | Failed | Success Rate |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| URL | 5 cm | 30° | Low lighting | 56 | 12 | 44 | 21.4% |
| URL | 5 cm | 45° | Low lighting | 21 | 1 | 20 | 4.8% |
| URL | 10 cm | 0° | Normal indoor | 68 | 0 | 68 | 0.0% |
| URL | 10 cm | 30° | Normal indoor | | | | |
| URL | 10 cm | 45° | Normal indoor | | | | |
| Plain text | 10 cm | 0° | Normal indoor | 68 | 0 | 68 | 0.0% |
| Plain text | 10 cm | 30° | Normal indoor | 64 | 0 | 64 | 0.0% |
| Plain text | 10 cm | 45° | Normal indoor | | | | |
| Plain text | 20 cm | 45° | Normal indoor | 66 | 0 | 66 | 0.0% |

---

## 3. Lighting Test (Distance: 5–10 cm, Angle: 0°)

| Payload | Distance | Angle | Lighting | Attempts | Successful | Failed | Success Rate |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| URL | 5 cm | 0° | Low lighting | 17 | 17 | 0 | 100.0% |
| Wi-Fi config | 5 cm | 0° | Low lighting | 17 | 15 | 2 | 88.2% |
| Wi-Fi config | 5 cm | 30° | Low lighting | 60 | 0 | 60 | 0.0% |
| Wi-Fi config | 10 cm | 0° | Low lighting | 64 | 0 | 64 | 0.0% |
| URL | 10 cm | 0° | Bright lighting | | | | |
| URL | 10 cm | 0° | Normal indoor | 68 | 0 | 68 | 0.0% |
| URL | 10 cm | 0° | Low lighting | | | | |
| Plain text | 10 cm | 0° | Bright lighting | | | | |
| Plain text | 10 cm | 0° | Normal indoor | 68 | 0 | 68 | 0.0% |
| Plain text | 10 cm | 0° | Low lighting | | | | |

---

## 4. Measured Performance Summary (from UART `PERF (5s)` Logs)

| Metric | Observed Value | Notes |
| :--- | :--- | :--- |
| Decode time (active QR) | `236.30 – 250.72 ms` (session min `21.19 ms`, avg `28.26 ms`, max `265.42 ms`) | Measured via `esp_timer_get_time()` during `URL \| 5 cm \| 0° \| Low lighting` |
| `who_qrcode` CPU load | `81.5% – 83.0%` active (session avg `36.0%`, max `85.0%`) | Measured over 5 s window via FreeRTOS `uxTaskGetSystemState()` |
| Idle baseline (no QR in view) | CPU `32.2%` (avg `33.0%`, max `33.6%`), decode avg `24.81 ms` | Measured on COM3 |
