# Roadmap: RESCUEGRID

## Overview

RESCUEGRID delivers a complete offline-first ESP32 disaster SOS intake, explainable triage, and coordinator dispatch appliance across four sequential phases: establishing the offline Wi-Fi SoftAP + crash-safe intake pipeline (Phase 1), adding pure-C++ priority/duplicate intelligence and lifecycle state management (Phase 2), building the zero-CDN coordinator dashboard (Phase 3), and proving reliability under stress and power-loss recovery (Phase 4).

## Phases

- [ ] **Phase 1: Offline Transaction Pipeline** - Wi-Fi SoftAP + captive portal, crash-safe NVS/LittleFS persistence, idempotent REST API, and offline mobile SOS form
- [ ] **Phase 2: Decision Engine & Operational Lifecycle** - Explainable P0–P3 priority engine, non-destructive duplicate detection, lifecycle state machine, responder roster, and `/audit.jsonl`
- [ ] **Phase 3: Coordinator Command Dashboard** - Zero-dependency `/dashboard` UI with 3s polling, triage reasons, duplicate linking, responder assignment, and system health bar
- [ ] **Phase 4: Stress Testing & Expo Demo Rehearsal** - Automated Python 50–100 request load/latency harness, power-cycle resilience check, and Urban Flood expo rehearsal

## Phase Details

### Phase 1: Offline Transaction Pipeline
**Goal**: A phone connects to `RESCUEGRID-SOS` Wi-Fi with zero internet, gets redirected to the SOS portal, submits an SOS idempotently, and the record survives an ESP32 power cycle without corruption or ID collision.
**Depends on**: Nothing (first phase)
**Requirements**: [INFRA-01, INFRA-02, WIFI-01, WIFI-02, STOR-01, STOR-02, API-01, API-02, PORTAL-01]
**Success Criteria** (what must be TRUE):
  1. `pio run -e esp32doit-devkit-v1` and `pio run -t buildfs` succeed cleanly with zero external CDN dependencies in `data/`.
  2. Phones connecting to `RESCUEGRID-SOS` (`192.168.4.1`, max 8 stations) are auto-redirected to `/` via DNS wildcard and OS captive-portal probes.
  3. Submitting the mobile SOS form creates an `INC-XXXX` record in RAM and `/incidents.json`, and double-tapping with the same `client_token` does not create duplicate incidents.
  4. Power-cycling the ESP32 increments NVS `boot_count`, reloads all previously saved incidents from `/incidents.json`, and issues the next non-colliding `INC-XXXX` ID.
**Plans**: 4 plans

Plans:
- [x] 01-01: Project scaffold, `platformio.ini`, `AGENTS.md`, `config.h`, and core `Incident` data contract
- [x] 01-02: Wi-Fi SoftAP (`RESCUEGRID-SOS`, max 8 clients) and `DNSServer` captive portal (`wifi_ap`)
- [x] 01-03: Crash-safe NVS `Preferences` boot/ID counter and atomic `LittleFS` persistence (`persistence`)
- [ ] 01-04: Chunk-safe `AsyncWebServer` REST API (`POST/GET /api/incidents`, `GET /api/system`) and offline mobile SOS portal (`data/index.html`, `app.css`, `sos.js`) — Tasks 1–2 built; awaiting hardware checkpoint (Task 3)

### Phase 2: Decision Engine & Operational Lifecycle
**Goal**: Incoming SOS records are deterministically prioritized (`P0`–`P3`) with explainable reasons, checked for duplicates without silent deletion, and managed through a validated responder lifecycle with persistent audit logging.
**Depends on**: Phase 1
**Requirements**: [TRIAGE-01, TRIAGE-02, LIFE-01, LIFE-02, TEST-01]
**Success Criteria** (what must be TRUE):
  1. `pio test -e native` passes 100% of unit tests for `priority_engine` and `duplicate_detector` without `<Arduino.h>`.
  2. Invalid lifecycle transitions return `400 Bad Request` while valid transitions persist atomically and append to `/audit.jsonl`.
  3. `POST /api/incidents/:id/merge` links suspected duplicate records to a parent without deleting child incidents.
**Plans**: 3 plans

Plans:
- [x] 02-01: Pure C++ `priority_engine` (`P0`–`P3` + reasons), `duplicate_detector`, and Unity unit tests
- [x] 02-02: Bounded `/audit.jsonl` logger (`AuditLogManager`), NVS `coordinator_pin`, lifecycle FSM, responder roster, and non-destructive merge
- [x] 02-03: Full REST API routes (`detail`, `status`, `assign`, `merge`, `verify`, `responders`, `audit`) + hardened captive-portal & JSON handlers (hardware smoke verify pending ESP32 connection)

### Phase 3: Coordinator Command Dashboard
**Goal**: Coordinators monitor live prioritized incidents, inspect triage reasoning, verify/link duplicates, assign teams, and track ESP32 health from `http://192.168.4.1/dashboard` with zero external requests.
**Depends on**: Phase 2
**Requirements**: [DASH-01, DASH-02, DASH-03]
**Success Criteria** (what must be TRUE):
  1. `/dashboard` polls `/api/incidents` and `/api/system` every 3 seconds with zero console errors and zero external network requests.
  2. Cards render `P0`–`P3` colors, `priority_reasons[]`, one-click Verify, duplicate merge actions, responder assignment, and resolution notes.
**Plans**: TBD (Deferred per user — backend APIs ready; `data/dashboard.html` & `data/js/dashboard.js` pending)

### Phase 4: Stress Testing & Expo Demo Rehearsal
**Goal**: Prove production-grade reliability and latency under load plus mid-demo power-loss recovery for the Urban Flood scenario.
**Depends on**: Phase 3
**Requirements**: [PERF-01, DEMO-01]
**Success Criteria** (what must be TRUE):
  1. Python load script delivers 50–100 SOS requests over `RESCUEGRID-SOS` with median latency `< 1000 ms` and zero dropped records.
  2. Mid-demo USB power unplug and reconnect preserves all incidents, assignments, and `/audit.jsonl` at `boot_count + 1`.
**Plans**: 1 plan

Plans:
- [ ] 04-01: Zero-dependency Python verification, 50-request latency benchmark, and USB power-cycle recovery harness (`scripts/stress_test.py` built; awaiting physical ESP32 connection)

## Progress

| Phase | Plans Complete | Status | Completed |
|-------|----------------|--------|-----------|
| 1. Offline Transaction Pipeline | 3/4 | Firmware & portal built; awaiting ESP32 USB verify | - |
| 2. Decision Engine & Operational Lifecycle | 3/3 | Code & 22 native tests built; awaiting ESP32 smoke verify | - |
| 3. Coordinator Command Dashboard | 0/0 | Deferred per user (backend APIs ready; UI pending) | - |
| 4. Stress Testing & Expo Demo Rehearsal | 0/1 | Stress harness built; awaiting ESP32 hardware run | - |
