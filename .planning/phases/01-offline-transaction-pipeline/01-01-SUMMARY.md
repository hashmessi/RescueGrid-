---
phase: 01-offline-transaction-pipeline
plan: 01
subsystem: infra
tags: [platformio, esp32, cpp17, incident-model]
provides:
  - PlatformIO configuration with src_dir=firmware/src, no_ota.csv partitions, and native Unity env
  - Pure C++17 Incident and IncidentInput structs in firmware/src/models/incident.h
  - Shared ArduinoJson v7 serialization helpers in firmware/src/models/incident_json.h
affects: [01-02, 01-03, 01-04, phase-02]
tech-stack:
  added: [AsyncTCP@3.6.1, ESPAsyncWebServer@3.12.1, ArduinoJson@7.4.3, Unity@2.6.1]
  patterns: [pure-cpp-model-boundary, central-config-constants]
key-files:
  created: [firmware/src/models/incident.h, firmware/src/models/incident_json.h]
  modified: [platformio.ini, firmware/src/config.h, firmware/src/main.cpp]
key-decisions:
  - Switched board_build.partitions to no_ota.csv after default 1.25 MB partition hit 99.9% flash usage
duration: 5min
completed: 2026-12-10
---

# Phase 1 Plan 01: Project Config & Pure C++ Incident Model Summary

**Configured PlatformIO `esp32doit-devkit-v1` + `native` environments with `no_ota.csv` partitions and defined the pure-C++ `Incident` contract.**

## Accomplishments
- Configured `platformio.ini` with `src_dir = firmware/src`, `board_build.filesystem = littlefs`, `board_build.partitions = no_ota.csv`, and `[env:native]`.
- Created `firmware/src/models/incident.h` with zero `<Arduino.h>` dependencies and `firmware/src/models/incident_json.h` for shared JSON serialization.

## Files Created/Modified
- `platformio.ini` — Multi-environment PlatformIO build and partition configuration
- `firmware/src/config.h` — SoftAP, NVS, LittleFS, and memory/body bounds
- `firmware/src/models/incident.h` — Pure C++ `Incident` and `IncidentInput` structs
- `firmware/src/models/incident_json.h` — Shared `ArduinoJson` v7 `toJson`/`fromJson` helpers

## Next Phase Readiness
Ready for Wave 2 (`wifi_ap` and `persistence`) and Phase 2 pure-C++ priority/duplicate engines.
