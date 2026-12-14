# RESCUEGRID — Agent Instructions

## Hardware Target
- **Board:** 30-pin ESP32 DEVKITV1 (`esp32doit-devkit-v1`, ESP32-WROOM-32, 4 MB Flash, 520 KB SRAM, CP2102 USB-UART).
- **Standalone Build:** No external sensors, displays, or cloud services. Everything runs locally over Wi-Fi SoftAP.

## Build, Flash & Monitor Commands
Run all commands from the project root (`RESCUEGRID/`):
- **Compile firmware:** `pio run -e esp32doit-devkit-v1` (or `pio run`, default env)
- **Flash firmware:** `pio run -t upload`
- **Flash web UI (`data/` -> LittleFS):** `pio run -t uploadfs`
- **Run native logic tests (requires local g++/clang):** `pio test -e native`
- **Check connected port:** `pio device list`
- **Read serial logs:** `pio device monitor -b 115200` (Always stop/close the monitor before running `upload` or `uploadfs` so the serial port is not locked.)

## Strict Architecture Rules
1. **100% Offline-First:** Never add external CDNs (no Tailwind CDN, Google Fonts, or external JS libraries), cloud databases (no Firebase/Supabase), or internet-dependent auth. All HTML, CSS, and JS must live locally inside `data/`.
2. **Modular C++ Structure:** Do not put all logic in `firmware/src/main.cpp`. Follow this layout (`src_dir = firmware/src` in `platformio.ini`):
   - `firmware/src/network/` (`wifi_ap.h/.cpp`, `http_server.h/.cpp`)
   - `firmware/src/incidents/` (`incident_manager.h/.cpp`, `priority_engine.h/.cpp`, `duplicate_detector.h/.cpp`)
   - `firmware/src/storage/` (`persistence.h/.cpp`, `audit_log.h/.cpp`)
   - `firmware/src/models/` (`incident.h`)
   - `firmware/src/config.h`
   - `data/` (`index.html`, `dashboard.html`, `css/`, `js/`)
   - `test/` (`test_priority/`, `test_duplicate/`)
3. **Pure C++ Testability:** Keep `priority_engine` and `duplicate_detector` free of `<Arduino.h>` dependencies so `pio test -e native` runs without ESP32 hardware.
4. **AsyncWebServer Safety:** Never call `delay()`, `yield()`, or heavy blocking flash I/O directly inside `AsyncWebServer` request callbacks. Handle chunked request bodies safely with bounded size limits, keep `LittleFS` writes atomic and prompt, and return HTTP responses cleanly.
5. **SoftAP Configuration:** Call `WiFi.softAP(ssid, password, channel, 0, 8)` so up to 8 clients (coordinator laptop + victim phones) can connect instead of the default 4. Include `DNSServer` wildcard redirection (`*` -> `192.168.4.1`) plus OS captive-portal probes (`/generate_204`, `/hotspot-detect.html`, `/connecttest.txt`, `/canonical.html`).
6. **Persistence & Recovery:**
   - Use `Preferences` (NVS namespace `"rescuegrid"`) for `boot_count` and monotonic `next_id` counter (`INC-0001`, `INC-0002`, ...).
   - Use `LittleFS` with atomic write-and-rename (`/incidents.tmp` -> `/incidents.json`) so sudden power loss never corrupts stored incidents.
   - Store relative elapsed timestamps (`millis()` + `boot_epoch`) since there is no RTC or NTP. Never fabricate wall-clock dates.
7. **Memory Discipline:** Use `ArduinoJson` v7 (`JsonDocument`). Cap active in-memory incidents (`MAX_INCIDENTS = 60`) and avoid unbounded `String` concatenation in loops.

## Workflow & Verification
- After every code change, run `pio run` to verify compilation before moving to the next file.
- Whenever files in `data/` change, remind the user or run `pio run -t uploadfs`.
