# QR Scanner Hardware Test Report

## How to Run Each Test
1. Open the browser preview (`http://<ESP32_IP>/`) to confirm the QR code is framed inside the 320×240 view.
2. Open **PlatformIO Serial Monitor** (`115200` baud on `COM3`) and **MQTT Explorer** (`broker.hivemq.com`, topic `esp32/qr/kowsy/result`).
3. Present each QR payload at the specified **Distance**, **Angle**, and **Lighting** for **5 attempts** (move the QR away for >3 seconds between attempts so debounce does not suppress valid decodes, or test against `QR DETECTED` / `DUPLICATE SUPPRESSED` logs).
4. Record `Attempts`, `Successful`, `Failed`, and calculate:

$$\text{Success Rate (\%)} = \frac{\text{Successful Decodes}}{\text{Total Attempts}} \times 100$$

---

## Test Payloads Used
1. **URL:** `https://q.me-qr.com/ua4az53i` (or any short URL)
2. **Plain text:** `Hello World`
3. **Wi-Fi config:** `WIFI:T:WPA;S:TestNetwork;P:TestPass123;;`
4. **Long text:** `ESP32-S3 Real-Time QR Code Scanner using ESP-WHO who_qrcode with GC2145 DVP camera, FreeRTOS tasks, SNTP timestamps, 3-second debounce, and MQTT publishing.`

---

## 1. Distance Test (Angle: 0°, Lighting: Normal indoor)

| Payload | Distance | Angle | Lighting | Attempts | Successful | Failed | Success Rate |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| URL | 5 cm | 0° | Normal indoor | | | | |
| URL | 10 cm | 0° | Normal indoor | | | | |
| URL | 20 cm | 0° | Normal indoor | | | | |
| URL | 30 cm | 0° | Normal indoor | | | | |
| URL | 40 cm | 0° | Normal indoor | | | | |
| Plain text | 5 cm | 0° | Normal indoor | | | | |
| Plain text | 10 cm | 0° | Normal indoor | | | | |
| Plain text | 20 cm | 0° | Normal indoor | | | | |
| Plain text | 30 cm | 0° | Normal indoor | | | | |
| Plain text | 40 cm | 0° | Normal indoor | | | | |
| Wi-Fi config | 5 cm | 0° | Normal indoor | | | | |
| Wi-Fi config | 10 cm | 0° | Normal indoor | | | | |
| Wi-Fi config | 20 cm | 0° | Normal indoor | | | | |
| Wi-Fi config | 30 cm | 0° | Normal indoor | | | | |
| Wi-Fi config | 40 cm | 0° | Normal indoor | | | | |
| Long text | 5 cm | 0° | Normal indoor | | | | |
| Long text | 10 cm | 0° | Normal indoor | | | | |
| Long text | 20 cm | 0° | Normal indoor | | | | |
| Long text | 30 cm | 0° | Normal indoor | | | | |
| Long text | 40 cm | 0° | Normal indoor | | | | |

---

## 2. Angle Test (Distance: 15–20 cm, Lighting: Normal indoor)

| Payload | Distance | Angle | Lighting | Attempts | Successful | Failed | Success Rate |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| URL | 20 cm | 0° | Normal indoor | | | | |
| URL | 20 cm | 15° | Normal indoor | | | | |
| URL | 20 cm | 30° | Normal indoor | | | | |
| URL | 20 cm | 45° | Normal indoor | | | | |
| Plain text | 20 cm | 0° | Normal indoor | | | | |
| Plain text | 20 cm | 15° | Normal indoor | | | | |
| Plain text | 20 cm | 30° | Normal indoor | | | | |
| Plain text | 20 cm | 45° | Normal indoor | | | | |

---

## 3. Lighting Test (Distance: 20 cm, Angle: 0°)

| Payload | Distance | Angle | Lighting | Attempts | Successful | Failed | Success Rate |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| URL | 20 cm | 0° | Bright lighting | | | | |
| URL | 20 cm | 0° | Normal indoor | | | | |
| URL | 20 cm | 0° | Low lighting | | | | |
| Plain text | 20 cm | 0° | Bright lighting | | | | |
| Plain text | 20 cm | 0° | Normal indoor | | | | |
| Plain text | 20 cm | 0° | Low lighting | | | | |

---

## 4. Measured Performance Summary (from UART `PERF (5s)` Logs)

| Metric | Observed Value | Notes |
| :--- | :--- | :--- |
| Decode time (min / avg / max) | | Record from `decode ms: min=... avg=... max=...` during active QR scans |
| `who_qrcode` CPU load (avg / max) | | Record from `who_qrcode CPU=...% (avg=...%, max=...%)` over 5 s window |
| Idle baseline (no QR in view) | CPU 32.2% (avg 33.0%, max 33.6%), decode avg 24.81 ms | Measured on COM3 |
