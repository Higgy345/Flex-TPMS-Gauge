<img width="271" height="365" alt="Screenshot 2026-11-18 164741" src="https://github.com/user-attachments/assets/d9b48de3-aaf1-436d-9070-3f7e67b3e2a9" />

# 2018 Ford Flex (3.5L NA / 6F50) Round OBD2 BLE Gauge

Custom auxiliary round gauge built on a **Waveshare ESP32-S3-Touch-AMOLED-1.75** (native 466×466 CO5300 AMOLED) communicating wirelessly with a **Vgate iCar Pro BLE 4.0** OBD2 adapter.

---

## 1. Hardware & Display

- **Board:** Waveshare ESP32-S3-Touch-AMOLED-1.75 (16 MB Flash, 8 MB OPI PSRAM)
- **Display:** Integrated 1.75" 466×466 round CO5300 AMOLED driven over QSPI (`GPIO 4–7`, `GPIO 12`, `GPIO 38`, `GPIO 39`) — no external TFT or backlight wiring required
- **Renderer:** Native 466×466 16-bit full-frame LovyanGFX sprite allocated in OPI PSRAM with anti-aliased UI elements, AMOLED true-black background, and smooth vector/GFX typography
- **Control:** Onboard `BOOT` button (`GPIO 0`)
- **OBD2 Adapter:** Vgate iCar Pro BLE 4.0 (auto-discovered via BLE GATT Service `0x18F0` / device name)

---

## 2. Gauge Views & Controls (`BOOT` Button — GPIO 0)

Every screen features an outer status ring (Ford Blue when live, Amber in Demo Mode or on warnings, Red on critical alerts), a bottom BLE/OBD status pill, and page indicator dots.

- **Short Press (`BOOT` button):** Cycles through 4 screens:
  1. **All-in-One Dashboard** *(default boot screen)*: Top-down 2018 Ford Flex silhouette with 4 color-coded wheels and corner TPMS cards (`LF`, `RF`, `LR`, `RR`), **Coolant Temp** & **6F50 Trans Temp** with range bars at the top, and **Intake Air Temp** & **Battery Voltage** at the bottom.
  2. **Big 4-Corner TPMS:** Extra-large corner tire pressure readouts (`FRONT L`, `FRONT R`, `REAR L`, `REAR R`) with per-tire pressure bars marked at the `35 PSI` target and alert card highlights.
  3. **3.5L / 6F50 Vitals:** Four stacked vital cards for **Trans Fluid Temp**, **Engine Coolant Temp**, **Intake Air Temp**, and **Battery Voltage** with range progress bars.
  4. **BLE / ELM Debug Log:** Live 13-line diagnostic terminal showing BLE discovery, GATT characteristic locking, and ELM327 responses.
- **Long Press (`BOOT` button for 1.2s):** Toggles **Bench Demo Mode** on/off to preview all screens and color alerts on your desk without plugging into the vehicle. *(Set `START_IN_DEMO_MODE` to `true` in `include/config.h` to boot directly into Demo Mode.)*

---

## 3. Alert Thresholds

Configured in `include/config.h` (2018 Ford Flex door-jamb target: **35 PSI**):

| Metric | Normal (Green) | Warning (Amber) | Critical (Red) |
| :--- | :--- | :--- | :--- |
| **Tire Pressure** | `30.1 – 40.9 PSI` | `≤ 30.0` or `≥ 41.0 PSI` | `≤ 26.0` or `≥ 45.0 PSI` |
| **6F50 Trans Temp** | `< 215 °F` | `≥ 215 °F` | `≥ 235 °F` |
| **Coolant Temp** | `< 218 °F` | `≥ 218 °F` | `≥ 230 °F` |
| **Battery Voltage** | `> 12.2 V` | `≤ 12.2 V` | `≤ 11.7 V` |

---

## 4. 2018 Ford Flex PIDs Used

| Parameter | Module Header | Mode + PID | Formula |
| :--- | :--- | :--- | :--- |
| **Left Front Tire (PSI)** | `726` (BCM) | `222813` | `(((256 * A) + B) / 3 + 22/3) * 0.145038` |
| **Right Front Tire (PSI)** | `726` (BCM) | `222814` | `(((256 * A) + B) / 3 + 22/3) * 0.145038` |
| **Right Rear Tire (PSI)** | `726` (BCM) | `222815` | `(((256 * A) + B) / 3 + 22/3) * 0.145038` |
| **Left Rear Tire (PSI)** | `726` (BCM) | `222816` | `(((256 * A) + B) / 3 + 22/3) * 0.145038` |
| **6F50 Trans Fluid Temp (°F)** | `7E0` (PCM) | `221E1C` | `((signed(A*256 + B)) * (9 / 80)) + 32` |
| **Engine Coolant Temp (°F)** | `7E0` (PCM) | `0105` | `((A - 40) * 1.8) + 32` |
| **Intake Air Temp (°F)** | `7E0` (PCM) | `010F` | `((A - 40) * 1.8) + 32` |
| **Battery Voltage (V)** | Adapter | `ATRV` | Direct float parse |

---

## 5. Build & Flash (PlatformIO)

```bash
# Build firmware
pio run

# Upload to Waveshare ESP32-S3-Touch-AMOLED-1.75
pio run -t upload

# Open USB Serial monitor (115200 baud)
pio device monitor
```
