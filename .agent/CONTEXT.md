# RESCUEGRID Context

- **Target:** 30-pin ESP32 DEVKITV1 (`esp32doit-devkit-v1`, 4 MB Flash, 520 KB SRAM, CP2102 USB-UART). 100% offline-first (zero external CDNs, zero cloud DBs).
- **Layout:** `platformio.ini` sets `src_dir = firmware/src`, `data_dir = data`, `test_dir = test`, `board_build.filesystem = littlefs`, `board_build.partitions = no_ota.csv` (2 MB app0 + ~1.875 MB LittleFS).
- **Core Modules:**
  - `firmware/src/models/incident.h` (pure C++17, no `<Arduino.h>`) & `incident_json.h` (shared `ArduinoJson` v7 mapping)
  - `firmware/src/incidents/priority_engine.*` & `duplicate_detector.*` (pure C++17, zero Arduino/ArduinoJson)
  - `firmware/src/incidents/incident_manager.*` (FreeRTOS mutex, FSM `RECEIVED->REVIEWED->ASSIGNED->IN_PROGRESS->RESOLVED`, responder roster, non-destructive merge, `P0`-`P3` + age sorting)
  - `firmware/src/storage/persistence.*` (NVS `"rescuegrid"` `boot_count`/`next_id`/`coord_pin`; `/incidents.wal` append + atomic `/incidents.tmp` -> `/incidents.json` compaction every 20 entries and on boot/updates via `BufferedFilePrint`) & `audit_log.*` (`/audit.jsonl` ring capped at 100)
  - `firmware/src/network/wifi_ap.*` (SoftAP max 8 stations, wildcard DNS port 53) & `http_server.*` (`AsyncURIMatcher::exact` + prefix subroutes, captive portal probes, chunked `sendChunkedJsonArray` for `/api/incidents` & `/api/audit`, pre-measured `sendJsonDocument` for small payloads, chunk-safe `MAX_HTTP_BODY_BYTES = 4096`, `serveStatic` allowlist)
- **Non-Obvious Facts:**
  - Host Windows lacks `g++`/`clang` on PATH (`pio test -e native` needs MinGW/LLVM); native Unity tests run cleanly via MSVC 2022 `cl.exe` (`vcvars64.bat`) linking `.pio/libdeps/.../Unity/src/unity.c`.
  - `coord_pin` is stored in NVS, but coordinator REST routes currently accept requests without PIN auth so smoke/stress tests and Phase 3 UI iteration work frictionlessly.
  - PlatformIO CLI commands (`pio run`, `pio device list`) require running outside sandbox on Windows due to `C:\Users\Hashvanth\.platformio\appstate.json`.
