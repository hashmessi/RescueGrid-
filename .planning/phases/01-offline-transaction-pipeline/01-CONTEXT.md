# Phase 1: Offline Transaction Pipeline - Context

**Gathered:** 2026-12-10
**Status:** Ready for planning
**Source:** Derived from `rescuegrid_agentic_build_plan.md` & `AGENTS.md`

<domain>
## Phase Boundary

Deliver the end-to-end offline intake transaction pipeline on ESP32 DEVKITV1:
- Wi-Fi SoftAP (`RESCUEGRID-SOS` / `rescue2026`, channel 1, max 8 clients) at `192.168.4.1/24`
- Wildcard `DNSServer` + OS captive-portal probes (`/generate_204`, `/hotspot-detect.html`, `/connecttest.txt`, `/canonical.html`)
- Crash-safe NVS `Preferences` (`"rescuegrid"`) for `boot_count` and monotonic `next_id` (`INC-0001`...)
- Atomic `LittleFS` persistence (`/incidents.tmp` -> `/incidents.json`) capped at `MAX_INCIDENTS = 60`
- Chunk-safe `ESPAsyncWebServer` REST API (`POST /api/incidents`, `GET /api/incidents`, `GET /api/system`)
- Zero-CDN mobile-first Victim SOS Portal (`data/index.html`, `data/css/app.css`, `data/js/sos.js`) with client-generated `client_token` idempotency

</domain>

<decisions>
## Implementation Decisions

### PlatformIO & Project Layout
- `platformio.ini` configures `[platformio] src_dir = firmware/src`, `data_dir = data`, `test_dir = test`, `default_envs = esp32doit-devkit-v1`.
- Library pins: `esp32async/AsyncTCP @ ^3.6.1`, `esp32async/ESPAsyncWebServer @ ^3.12.1`, `bblanchon/ArduinoJson @ ^7.4.3`.
- `[env:native]` is declared with `platform = native`, `test_framework = unity`, `-std=c++17`, `-DUNIT_TEST` for pure C++ logic tests in Phase 2 (requires local `g++`/`clang` on Windows).

### Network & Captive Portal
- SoftAP SSID `RESCUEGRID-SOS`, passphrase `rescue2026`, channel `1`, `ssid_hidden = 0`, `max_connection = 8`.
- Static SoftAP IP `192.168.4.1`, gateway `192.168.4.1`, subnet `255.255.255.0`.
- `DNSServer` resolves `*` on UDP port `53` to `192.168.4.1`, processed via `dnsServer.processNextRequest()` in `loop()`.
- Captive portal routes (`/generate_204`, `/hotspot-detect.html`, `/connecttest.txt`, `/canonical.html`, plus `onNotFound` non-`/api/` fallback) return `302` redirect to `http://192.168.4.1/`.

### Persistence & Schema
- `Incident` struct uses bounded/fixed fields or `std::string` (no `<Arduino.h>` in `models/incident.h` so Phase 2 pure C++ engines can include it cleanly).
- NVS namespace `"rescuegrid"` stores `boot_count` (incremented once per boot) and `next_id` (monotonic uint32_t, formatted as `INC-%04u`).
- `LittleFS` atomic save writes to `/incidents.tmp`, flushes and closes the file, removes existing `/incidents.json` if needed before `LittleFS.rename("/incidents.tmp", "/incidents.json")` so ESP32 VFS rename never fails on existing target.
- Honest timekeeping: `created_at_ms = millis()`, `updated_at_ms = millis()`, `boot_epoch = boot_count`. Never fabricate wall-clock dates.

### REST API & Victim Portal
- `POST /api/incidents` accumulates chunked `AsyncWebServer` body bytes into a per-request buffer guarded by `MAX_HTTP_BODY_BYTES = 4096` (returns `413` on overflow, `400` on invalid JSON or missing required fields `area`, `category`).
- Idempotency: if `client_token` matches an active or stored incident in RAM, return HTTP `200` with the existing incident JSON instead of creating a duplicate.
- Capacity guard: when `incidents.size() >= MAX_INCIDENTS` (`60`), return `507 Insufficient Storage` (or reject cleanly with clear JSON error) instead of crashing heap.
- Mobile SOS Portal (`data/index.html`, `data/css/app.css`, `data/js/sos.js`): zero external CDNs/fonts, large tap targets (>= 48px), high-contrast dark/emergency palette, persistent `client_token` generated per submission attempt (cleared only on `201`/`200` success so retries stay idempotent), plus Loading, Empty, Error, Success, and Disabled UI states.

</decisions>

<canonical_refs>
## Canonical References

- `rescuegrid_agentic_build_plan.md` — Master 4-phase architecture, data schema, REST endpoints, and Phase 1–4 gates
- `AGENTS.md` — Hardware target, modular layout, AsyncWebServer safety, SoftAP, persistence, and memory discipline rules
- `platformio.ini` — PlatformIO environments, library pins, `src_dir = firmware/src`, `board_build.filesystem = littlefs`

</canonical_refs>

<deferred>
## Deferred Ideas

- Explainable priority scoring (`P0`–`P3`) and duplicate detection (`priority_engine`, `duplicate_detector`) — Phase 2 (Phase 1 sets default `severity = "P1"` or `"UNTRIAGED"` / `"RECEIVED"` placeholder or simple initial value until Phase 2 wires `evaluatePriority`)
- Lifecycle transitions (`PATCH /api/incidents/:id/status`), responder assignment, merge, and `/audit.jsonl` — Phase 2
- Coordinator Command Dashboard (`data/dashboard.html`, `data/js/dashboard.js`) — Phase 3
- Python 50–100 request stress harness — Phase 4

</deferred>
