# RESCUEGRID State

- **Goal:** Hardware verification and Expo readiness for the offline-first ESP32 emergency triage system.
- **Done:**
  - Erased pre-existing flash/NVS (`COM3`), uploaded LittleFS (`data/`), and flashed firmware (`RAM 14.2%`, `Flash 68.3%`).
  - Verified serial boot logs (`SoftAP 'RESCUEGRID-SOS' at 192.168.4.1`, `AsyncWebServer` port 80, `LittleFS` + `NVS` + `AuditLog`).
  - Verified 22/22 native Unity tests (`test_priority`: 12/12, `test_duplicate`: 10/10) via MSVC 2022 `/std:c++17`.
  - Fixed 3 real-hardware defects uncovered during testing:
    1. `http_server.cpp`: switched exact routes (`/api/incidents`, `/api/system`, `/api/responders`, `/api/audit`, `/dashboard`) from plain-string `URIMatchAuto` to `AsyncURIMatcher::exact(...)` so `/api/incidents/:id/*` subroutes are not hijacked.
    2. `http_server.cpp`: streamed `/api/incidents` and `/api/audit` via `AsyncChunkedResponse` (`sendChunkedJsonArray`) to eliminate `503 Low heap` fragmentation errors on 55–60 incident payloads.
    3. `buffered_file_print.h`, `persistence.*`, `audit_log.cpp`, `incident_manager.cpp`: added block-buffered LittleFS `Print` + crash-safe `/incidents.wal` append with 20-entry atomic `/incidents.tmp` -> `/incidents.json` compaction and boot WAL replay (cutting 50-request concurrent stress median from `4356.7 ms` to `960.2 ms` with 0 failures / 0 dropped records).
  - Verified full hardware suite against `http://192.168.4.1`:
    - `smoke` (13/13 checks PASS, `0/60 -> 3/60`).
    - `stress --count 50 --concurrency 4` (`50/50` created in `12.89s`, `0` failures, `0` dropped, `median=960.2 ms < 1000 ms`).
    - `recovery` across reboot (`boot_count 12 -> 13`, `53/53` incidents survived including `10` WAL records replayed on boot; also `60/60` capacity-cap + recovery verified earlier).
    - Captive portal `/generate_204` (`302`), static storage deny (`/incidents.json`, `/audit.jsonl` -> `302`), and Playwright headless Edge UI checks (`/` and `/dashboard`: 0 console errors, 0 bad responses, 0 external network requests, 0 overflow at `1440x900` and `375x812`).
- **Next:**
  - Optional: reset LittleFS (`pio run -t uploadfs --upload-port COM3`) before live Expo demo if you want a clean `0/60` incident slate (`53` test incidents currently stored on the ESP32).
  - Reconnect Windows `Wi-Fi` to your normal AP when finished testing `RESCUEGRID-SOS`.
- **Blockers / Open Notes:** No `g++` on Windows PATH for `pio test -e native` (MSVC `cl.exe` fallback passes 22/22); `upload_speed` set to `115200` in `platformio.ini` for reliable CP2102 flashing over USB.
