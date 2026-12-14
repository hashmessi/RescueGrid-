---
phase: 01-offline-transaction-pipeline
plan: 03
subsystem: storage
tags: [nvs, preferences, littlefs, atomic-write, persistence]
provides:
  - PersistenceManager managing NVS boot_count/next_id counters and atomic LittleFS temp-to-final JSON writes
affects: [01-04, phase-02]
tech-stack:
  added: [Preferences, LittleFS, ArduinoJson@7.4.3]
  patterns: [atomic-temp-rename, nvs-monotonic-id, temp-file-crash-recovery]
key-files:
  created: [firmware/src/storage/persistence.h, firmware/src/storage/persistence.cpp]
  modified: []
key-decisions:
  - Added crash-recovery fallback loading the temp file on boot if the primary incidents file is absent or unreadable
duration: 5min
completed: 2026-12-10
---

# Phase 1 Plan 03: Crash-Safe NVS & LittleFS Persistence Summary

**Implemented `PersistenceManager` with NVS monotonic `INC-XXXX` IDs, per-boot `boot_count`, and atomic LittleFS temp-file rename persistence.**

## Accomplishments
- Increments `boot_count` on startup and persists `next_id` in NVS namespace `"rescuegrid"`, syncing `next_id` above any loaded LittleFS records.
- Implements atomic write-flush-close-rename persistence using `ArduinoJson` v7 `JsonDocument` capped at `MAX_INCIDENTS = 60`.

## Files Created/Modified
- `firmware/src/storage/persistence.h` — `PersistenceManager` interface
- `firmware/src/storage/persistence.cpp` — NVS and atomic `LittleFS` implementation

## Next Phase Readiness
Ready for `IncidentManager` and `HttpServerManager` integration in Plan 01-04.
