# RESCUEGRID — Piezo Sensor Integration Research & Plan

## 1. Executive Summary

- **No open-source project drops in directly with *only* a bare piezo disc and jumper wires** without accounting for hardware protection and ESP32 SoftAP pin constraints.
- **Recommended Input Integration (Knock / Trapped-Survivor SOS Trigger):** Port a non-blocking analog peak + re-trigger masking algorithm (modeled on [`funkyfisch/arduino-knock-detector`](https://github.com/funkyfisch/arduino-knock-detector) and [`lukewakeford/madge-ician`](https://github.com/lukewakeford/madge-ician)) into a pure C++ module under `firmware/src/incidents/` that reads an **ADC1** pin (`GPIO 34`/`35`/`36`/`39`/`32`/`33`) and creates rate-limited incidents via `IncidentManager::createOrGetIdempotent(...)`.
- **Recommended Safe Jumper-Wire-Only Alternative (P0 Audible Alert Output):** If using a bare 2-wire passive piezo element with *only* jumper wires and no resistors/diodes, use it strictly as an **output buzzer** on `GPIO 32` or `GPIO 33` driven by ESP32 LEDC PWM via [`jcsb1994/Buzzer`](https://registry.platformio.org/libraries/jcsb1994/Buzzer) or [`hammikb/ESP32-Buzzer`](https://github.com/hammikb/ESP32-Buzzer) when unacknowledged `P0` incidents exist.

---

## 2. Current RESCUEGRID Hardware & Firmware Baseline

Verified from the current repository state:

- **Board Target:** `esp32doit-devkit-v1` (30-pin ESP32 DEVKITV1, Arduino framework on PlatformIO `espressif32`), configured in `platformio.ini`.
- **Active Peripherals & Pin Usage:** Zero GPIO or ADC pins are currently allocated in `firmware/src/`.
- **Continuous Wi-Fi SoftAP:** `WifiApManager` runs `WiFi.softAP(...)` (`RESCUEGRID-SOS` at `192.168.4.1`) continuously, serviced by `wifiAp.processDns()` in `firmware/src/main.cpp` alongside `ESPAsyncWebServer` (`firmware/src/network/http_server.h`).
- **Offline & Memory Bounds (`firmware/src/config.h`):**
  - `MAX_INCIDENTS = 60`
  - `MAX_AUDIT_ENTRIES = 100`
  - `100%` offline execution (no cloud DBs, external APIs, or external CDNs).
- **Testability Constraint (`AGENTS.md` & `platformio.ini`):**
  - Pure C++ logic modules (`priority_engine`, `duplicate_detector`) have no `<Arduino.h>` dependencies so `pio test -e native` (Unity) runs locally without ESP32 hardware.
  - No `delay()`, `yield()`, or blocking flash I/O inside `AsyncWebServer` callbacks or main loop tasks.

---

## 3. Hardware Constraints (Critical Before Wiring)

### 3.1 ADC1 vs. ADC2 Conflict with Wi-Fi SoftAP

On the classic ESP32, **ADC2 is shared with the Wi-Fi driver** and cannot be reliably read with `analogRead()` while `WiFi.softAP(...)` is active.

- **Do NOT use ADC2 pins:** `GPIO 0, 2, 4, 12, 13, 14, 15, 25, 26, 27`.
- **Use ONLY ADC1 pins exposed on the 30-pin DOIT DevKit V1:**
  - `GPIO 34`, `GPIO 35`, `GPIO 36 (VP)`, `GPIO 39 (VN)` — **Input-only** (no PWM/output, no internal pull-up/pull-down resistors). Good for analog piezo signal input.
  - `GPIO 32`, `GPIO 33` — **Bidirectional** (safe for analog input *and* digital/LEDC PWM output). Best pins for piezo buzzer output.

### 3.2 Bare 2-Wire Piezo Disc vs. 3-Pin Piezo Module

| Hardware Variant | Jumper-Wire-Only Safety | Electrical Reality |
| :--- | :--- | :--- |
| **Bare 2-wire piezo ceramic disc** (as input sensor) | **Unsafe** | Mechanical strikes can generate tens of volts (positive and negative AC spikes). ESP32 GPIOs are 3.3 V logic (~3.6 V absolute max) and can be permanently damaged without protection. |
| **3-pin piezo vibration module** (`VCC`, `GND`, `OUT`) | **Usable for light/moderate taps** | Typically includes an onboard 1 MΩ–10 MΩ bleed resistor (`VCC` → `3.3V`, `GND` → `GND`, `OUT` → ADC1). Heavy strikes can still spike >3.3 V without external clamping. |
| **Passive piezo disc / transducer** (as output buzzer) | **Safe** (low current) | Driven via ESP32 LEDC PWM on `GPIO 32` or `GPIO 33`. Active/magnetic buzzers drawing >25 mA should use an NPN transistor driver. |

**Minimal Safe Input Circuit (when using a bare 2-wire piezo disc as a sensor):**
```text
Piezo (+) ----+---- [ 1 kΩ series resistor ] ----> ESP32 ADC1 (e.g., GPIO 34)
              |
              +---- [ 3.3 V Zener diode ] --------> ESP32 GND (cathode to signal, anode to GND)
              |
              +---- [ 1 MΩ parallel resistor ] ---> ESP32 GND
              |
Piezo (-) ----+-----------------------------------> ESP32 GND
```

---

## 4. Open-Source Projects & Libraries Comparison

### 4.1 Input / Vibration / Knock Detection Candidates

| Project / Library | License & Status | Mechanism | RESCUEGRID Compatibility |
| :--- | :--- | :--- | :--- |
| [`funkyfisch/arduino-knock-detector`](https://github.com/funkyfisch/arduino-knock-detector) | MIT; Arduino Library Registry (`master`-maintained, 1 release tag) | Non-blocking `analogRead()` + `micros()` pulse separation state machine | **Good fit with tuning.** Non-blocking design preserves SoftAP responsiveness, but README notes AVR-oriented defaults and ESP ADC noise (`lowThreshold`/`noiseThreshold` must be calibrated for 12-bit 0–3.3 V ESP32 ADC1). |
| [`lukewakeford/madge-ician`](https://github.com/lukewakeford/madge-ician) | Apache-2.0 | ESP32-S3 multi-channel piezo peak capture, thresholds, and re-trigger masking | **Best algorithm reference.** Firmware targets ESP32-S3 USB-MIDI (not drop-in), but its peak + after-ring masking logic can be ported cleanly into a hardware-free C++ detector class for `pio test -e native`. |
| [`iarks/knockblock`](https://github.com/iarks/knockblock) | No formal OSI license (academic repo) | `PiezoListener` + `PatternCheck` interval matching | **Reference concept only.** Useful model for distinguishing intentional SOS tap cadence from ambient bumps, but avoid vendoring un-licensed code. |
| [`coniferconifer/ESP32-seismometer`](https://github.com/coniferconifer/ESP32-seismometer), [`wiryanatasunardi/IoT-Based-Earthquake-Detector`](https://github.com/wiryanatasunardi/IoT-Based-Earthquake-Detector), [`rppelayo/esp32-earthquake`](https://github.com/rppelayo/esp32-earthquake) | Various GitHub repos | MPU6050/MPU9250/SW-420 seismic detection + MQTT/Firebase/USGS API | **Poor fit.** Require I2C accelerometers or cloud services (forbidden by RESCUEGRID's 100% offline constraint). Only the **STA/LTA** (Short-Time/Long-Time Average) noise-filtering concept is reusable. |

### 4.2 Output / Audible Alarm & Morse SOS Candidates

| Project / Library | License & Status | Mechanism | RESCUEGRID Compatibility |
| :--- | :--- | :--- | :--- |
| [`jcsb1994/Buzzer`](https://registry.platformio.org/libraries/jcsb1994/Buzzer) | Apache-2.0; PlatformIO Registry; tested on ESP32 | Non-blocking `Buzzer.step()` tone/melody player using ESP32 LEDC channel | **Best output library fit.** Must verify whether the installed `espressif32` core uses Arduino-ESP32 v2.x (`ledcSetup`/`ledcAttachPin`) or v3.x (`ledcAttach`). |
| [`hammikb/ESP32-Buzzer`](https://github.com/hammikb/ESP32-Buzzer) | MIT; GitHub Releases | Non-blocking ESP32/S3 tone queue (frequency, duration, cycles) | **Strong output alternative.** Ideal for background P0 siren patterns without blocking `loop()`. Also verify Arduino-ESP32 v2.x vs v3.x `ledcAttach` compatibility. |
| [`arduinogetstarted/ezBuzzer`](https://registry.platformio.org/libraries/arduinogetstarted/ezBuzzer) | License listed as Unknown on Arduino Library Registry; PlatformIO Registry | Non-blocking active/passive buzzer wrapper | **Moderate fit.** Functional non-blocking API, but lacks an explicit OSI license file. |
| [`mchobby/MCHobby_ArduinoMorse_Library`](https://github.com/mchobby/MCHobby_ArduinoMorse_Library) / [`basepr1me/ESP32-Morse-Code`](https://github.com/basepr1me/ESP32-Morse-Code) | GitHub repos | Morse code / `SOS` audio & LED output | **Niche fit.** Useful only for audible Morse `SOS` beacons on `P0` emergencies. |

---

## 5. Integration Plan for RESCUEGRID

### Path A — Knock / Impact-to-SOS Sensor (Requires 3-Pin Module or Bleed/Clamp Circuit)

1. **Pin Assignment (`firmware/src/config.h`):**
   - Define `PIEZO_INPUT_PIN = 34` (ADC1_CH6, safe with SoftAP).
   - Define calibration & rate-limit constants: sample threshold, re-trigger mask window (ms), required knocks per burst (e.g., `>= 3` within `2000 ms`), and incident cooldown window (e.g., `60000 ms`) to protect `MAX_INCIDENTS = 60`.
2. **Pure C++ Detector Module (`firmware/src/incidents/piezo_detector.h/.cpp`):**
   - Keep free of `<Arduino.h>` so unit tests run under `pio test -e native`.
   - Implement peak detection, re-trigger masking (suppressing piezo after-ring), and burst/cadence counting driven by `(sample, now_ms)`.
3. **Native Unit Tests (`test/test_piezo/`):**
   - Verify single stray vibration does not trigger an incident.
   - Verify after-ring oscillations inside the mask window do not double-count.
   - Verify 3+ distinct knocks within the burst window emit one trigger and respect cooldown.
4. **Firmware Integration (`firmware/src/main.cpp`):**
   - Call `analogSetAttenuation(ADC_11db)` in `setup()`.
   - Poll `analogRead(RescueGridConfig::PIEZO_INPUT_PIN)` non-blockingly in `loop()` and pass `(sample, millis())` to `PiezoDetector`.
   - On trigger, construct an `IncidentInput` (e.g., `category = "structural_impact"` or `"trapped_sos"`, `immediate_danger = true`, deterministic time-bucketed `client_token`) and call `incidentManager.createOrGetIdempotent(input)`.
5. **UI / Verification (`data/` & `pio`):**
   - Confirm auto-created sensor incidents surface on `/dashboard` with clear `priority_reasons` and `UNVERIFIED` confidence.
   - Run `pio test -e native` and `pio run -e esp32doit-devkit-v1`.

### Path B — Audible P0 Alert Output (Safe with Bare 2-Wire Piezo + Jumper Wires)

1. **Pin Assignment (`firmware/src/config.h`):**
   - Define `PIEZO_BUZZER_PIN = 32` (bidirectional ADC1/PWM-capable pin).
2. **Non-Blocking Alert Driver (`firmware/src/network/` or `firmware/src/alerts/`):**
   - Add `jcsb1994/Buzzer` or `hammikb/ESP32-Buzzer` to `platformio.ini` (or implement a minimal non-blocking `ledcAttach` / `ledcWriteTone` state machine matching the installed Arduino-ESP32 core version).
   - Expose a non-blocking `update(bool hasUnacknowledgedP0, uint32_t nowMs)` ticked from `loop()`.
3. **IncidentManager Hook (`firmware/src/main.cpp`):**
   - Periodically (e.g., every 500 ms via `millis()`) check if any active incident has `severity == "P0"` and `status == "RECEIVED"`, and sound a short non-blocking alert cadence until a coordinator transitions it on `/dashboard`.

---

## 6. Unverified Items (Check Before Implementation)

1. **Exact Hardware Type in Hand:** Confirm whether the piezo sensor is a **2-wire bare disc**, a **3-pin vibration module with onboard resistor**, or an **active/passive buzzer**.
2. **Installed `espressif32` Core Version:** Run `pio run` / inspect `.pio` package metadata to verify whether `Arduino-ESP32` is **v2.x** (`ledcSetup`/`ledcAttachPin`) or **v3.x** (`ledcAttach`) before adding LEDC buzzer libraries.
3. **Upstream Repo Details:** Exact latest commit timestamps and open issue counts on `funkyfisch/arduino-knock-detector`, `jcsb1994/Buzzer`, and `hammikb/ESP32-Buzzer` were not inspected via full repo clone.
