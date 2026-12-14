# Requirements: RESCUEGRID

**Defined:** 2026-12-10
**Core Value:** A phone connects to `RESCUEGRID-SOS` with zero internet, submits an SOS, and that record is triaged, tracked, and survives sudden ESP32 power cycles without corruption or ID collisions.

## v1 Requirements

### Infrastructure & Toolchain

- [ ] **INFRA-01**: PlatformIO project compiles cleanly for `esp32doit-devkit-v1` with `src_dir = firmware/src`, `board_build.filesystem = littlefs`, `AsyncTCP`, `ESPAsyncWebServer`, and `ArduinoJson`.
- [ ] **INFRA-02**: Project includes `[env:native]` Unity test configuration and keeps `priority_engine` and `duplicate_detector` free of `<Arduino.h>` dependencies.

### Offline Network & Captive Portal

- [ ] **WIFI-01**: ESP32 starts Wi-Fi SoftAP (`RESCUEGRID-SOS`, `rescue2026`, channel 1, `max_connection = 8`) at `192.168.4.1/24`.
- [ ] **WIFI-02**: `DNSServer` wildcard (`*` -> `192.168.4.1`) and OS captive-portal detection routes (`/generate_204`, `/hotspot-detect.html`, `/connecttest.txt`, `/canonical.html`) redirect connected phones to the SOS portal.

### Crash-Safe Persistence

- [ ] **STOR-01**: NVS `Preferences` (`"rescuegrid"`) increments `boot_count` on every startup and generates monotonic `INC-XXXX` incident IDs that never collide across power cycles.
- [ ] **STOR-02**: `LittleFS` persistence loads `/incidents.json` on boot (capped at `MAX_INCIDENTS = 60`) and persists updates atomically via `/incidents.tmp` -> `/incidents.json` rename.

### Intake API & Mobile SOS Portal

- [ ] **API-01**: `POST /api/incidents` parses chunk-safe JSON bodies (bounded to 4096 bytes), validates required fields, enforces `client_token` idempotency, records `millis()` + `boot_epoch`, saves atomically, and returns HTTP `201` (or `200` on duplicate `client_token`).
- [ ] **API-02**: `GET /api/incidents` returns stored incidents and `GET /api/system` returns `boot_count`, `uptime_ms`, `free_heap`, `littlefs_used`, `connected_clients`, and `incident_count`.
- [ ] **PORTAL-01**: Mobile-first Victim SOS Portal (`data/index.html`, `data/css/app.css`, `data/js/sos.js`) loads from `LittleFS` with zero external CDNs, attaches a persistent/retry-safe `client_token`, and implements loading, empty, error, success, and disabled UI states.

### Triage & Operational Lifecycle (Phase 2)

- [ ] **TRIAGE-01**: Pure C++ `evaluatePriority()` classifies `P0`–`P3` with explainable `priority_reasons[]` and keeps `confidence` (`UNVERIFIED`/`VERIFIED`) independent of `severity`.
- [ ] **TRIAGE-02**: Pure C++ `detectDuplicate()` normalizes `area` + `landmark` and flags `possible_duplicate_of` or `related_incident` without deleting reports.
- [ ] **LIFE-01**: Incident lifecycle enforces valid transitions (`RECEIVED` -> `REVIEWED` -> `ASSIGNED` -> `IN_PROGRESS` -> `RESOLVED`), returning `400 Bad Request` on invalid transitions.
- [ ] **LIFE-02**: Endpoints `GET /api/incidents/:id`, `POST /api/incidents/:id/assign`, `POST /api/incidents/:id/merge`, and `GET /api/audit` manage responder roster, non-destructive linking, and bounded `/audit.jsonl` events.
- [ ] **TEST-01**: Native unit test suite (`pio test -e native`) passes 100% on priority rules and duplicate detection cases.

### Coordinator Command Dashboard (Phase 3)

- [ ] **DASH-01**: Coordinator dashboard (`data/dashboard.html`, `data/js/dashboard.js`) served at `/dashboard` polls `/api/incidents` and `/api/system` every 3 seconds with zero external network requests.
- [ ] **DASH-02**: Priority queue renders `P0`–`P3` color-coded cards with `priority_reasons[]`, one-click `Verify`, duplicate banners with `Link to Parent`, and expandable linked child reports.
- [ ] **DASH-03**: System health bar displays offline status, connected clients, boot #, uptime, free heap, and flash % alongside responder assignment, lifecycle buttons, and resolution notes modal.

### Stress Testing & Demo Verification (Phase 4)

- [ ] **PERF-01**: Local Python stress test fires 50–100 `POST /api/incidents` requests over `RESCUEGRID-SOS` with median latency `< 1000 ms` and zero dropped records.
- [ ] **DEMO-01**: Mid-operation ESP32 power-cycle recovery and Urban Flood expo demo flow succeed end-to-end.

## v2 Requirements

- **MESH-01**: ESP-NOW multi-node relay between multiple ESP32 rescue nodes.
- **AUTH-01**: PIN-protected coordinator endpoints using NVS `coordinator_pin`.

## Out of Scope

| Feature | Reason |
|---------|--------|
| Cloud database / Internet auth | Violates strict zero-internet disaster-grid requirement |
| External CDNs (Tailwind/Fonts/JS) | Breaks offline phones in airplane mode + Wi-Fi |
| Wall-clock RTC timestamps | ESP32 DEVKITV1 has no RTC battery or NTP; fabricated dates are forbidden |
| Hard-deleting duplicate SOS reports | Destroys audit trail; duplicates must link via `parent_id` |

## Traceability

| Requirement | Phase | Status |
|-------------|-------|--------|
| INFRA-01 | Phase 1 | Pending |
| INFRA-02 | Phase 1 | Pending |
| WIFI-01 | Phase 1 | Pending |
| WIFI-02 | Phase 1 | Pending |
| STOR-01 | Phase 1 | Pending |
| STOR-02 | Phase 1 | Pending |
| API-01 | Phase 1 | Pending |
| API-02 | Phase 1 | Pending |
| PORTAL-01 | Phase 1 | Pending |
| TRIAGE-01 | Phase 2 | Pending |
| TRIAGE-02 | Phase 2 | Pending |
| LIFE-01 | Phase 2 | Pending |
| LIFE-02 | Phase 2 | Pending |
| TEST-01 | Phase 2 | Pending |
| DASH-01 | Phase 3 | Pending |
| DASH-02 | Phase 3 | Pending |
| DASH-03 | Phase 3 | Pending |
| PERF-01 | Phase 4 | Pending |
| DEMO-01 | Phase 4 | Pending |

**Coverage:**
- v1 requirements: 19 total
- Mapped to phases: 19
- Unmapped: 0 ✓

---
*Requirements defined: 2026-12-10*
*Last updated: 2026-12-10 after initial roadmap definition*
