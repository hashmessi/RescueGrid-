# RESCUEGRID

## What This Is

RESCUEGRID is an offline-first disaster SOS intake, explainable triage, and responder coordination appliance running entirely on a single 30-pin ESP32 DEVKITV1 (`ESP32-WROOM-32`). Affected people connect their phones to a local Wi-Fi SoftAP (`RESCUEGRID-SOS`), get auto-redirected via captive portal to a mobile SOS form, and submit structured emergencies that coordinators triage on a local dashboard (`192.168.4.1/dashboard`) with zero internet or cloud dependencies.

## Core Value

A phone connects to `RESCUEGRID-SOS` with zero internet, submits an SOS, and that record is triaged, tracked, and survives sudden ESP32 power cycles without corruption or ID collisions.

## Requirements

### Validated

(None yet — scaffold initialized; ship Phase 1 to validate)

### Active

- [ ] Offline Wi-Fi SoftAP (`RESCUEGRID-SOS`, max 8 clients) + DNS captive portal auto-redirect
- [ ] Crash-safe NVS monotonic IDs (`INC-XXXX`) and atomic `LittleFS` persistence (`/incidents.tmp` -> `/incidents.json`)
- [ ] Idempotent chunk-safe REST API (`POST /api/incidents`, `GET /api/incidents`, `GET /api/system`) and offline Victim SOS Portal
- [ ] Pure C++ explainable priority engine (`P0`–`P3`) and non-destructive duplicate detection (`pio test -e native`)
- [ ] Validated incident lifecycle (`RECEIVED` -> `REVIEWED` -> `ASSIGNED` -> `IN_PROGRESS` -> `RESOLVED`), responder assignment, merge, and bounded `/audit.jsonl`
- [ ] Offline Coordinator Command Dashboard (`/dashboard`) with 3s polling, triage reasons, duplicate linking, and system health bar
- [ ] Automated stress test (50–100 requests, `< 1000 ms` median latency) and power-loss recovery rehearsal

### Out of Scope

- Cloud backends, Firebase/Supabase, or external CDNs (Tailwind CDN, Google Fonts, external JS) — violates strict offline-first disaster-grid constraint
- Fabricated wall-clock timestamps without RTC/NTP — must use `millis()` + `boot_epoch` honestly
- Silent deletion of duplicate reports — duplicates must be linked (`parent_id` / `possible_duplicate_of`) for auditability
- External hardware sensors, displays, or LoRa meshes in v1 — standalone ESP32 DEVKITV1 only

## Context

- **Hardware:** 30-pin ESP32 DEVKITV1 (`esp32doit-devkit-v1`, 4 MB Flash, 520 KB SRAM, CP2102 USB-UART).
- **Toolchain:** PlatformIO Core 6.2.0 on Python 3.12.10, `espressif32 @ 8.0.0` (Arduino ESP32 Core 3.x), `esp32async/AsyncTCP @ ^3.6.1`, `esp32async/ESPAsyncWebServer @ ^3.12.1`, `bblanchon/ArduinoJson @ ^7.4.3`.
- **Canonical Specs:** `rescuegrid_agentic_build_plan.md` and `AGENTS.md`.
- **Local Environment Note:** Windows host currently lacks `g++`/`clang` on PATH, so `[env:native]` unit tests in Phase 2 require installing MinGW-w64/MSYS2 or LLVM prior to `pio test -e native`.

## Constraints

- **Offline-First**: Zero external network calls or CDNs — all UI assets served from `LittleFS` (`data/`).
- **Memory & Flash Safety**: Cap in-memory incidents at `MAX_INCIDENTS = 60`; avoid unbounded `String` loops; never block inside `AsyncWebServer` callbacks.
- **Directory Layout**: `platformio.ini` sets `src_dir = firmware/src` to align `rescuegrid_agentic_build_plan.md` §2 with PlatformIO compilation.

## Key Decisions

| Decision | Rationale | Outcome |
|----------|-----------|---------|
| Set `src_dir = firmware/src` in `platformio.ini` | Aligns PlatformIO default `src/` lookup with `rescuegrid_agentic_build_plan.md` §2 modular layout | — Pending |
| Set `default_envs = esp32doit-devkit-v1` | Prevents `pio run` from failing when host lacks `g++` for `[env:native]` | — Pending |
| Use `esp32async` forks (`AsyncTCP` ^3.6.1, `ESPAsyncWebServer` ^3.12.1) | Required for Arduino ESP32 Core 3.x / ESP-IDF 5.x compatibility | — Pending |
| Atomic write-and-rename + `remove()` fallback on LittleFS | Prevents mid-write USB unplug corruption on `/incidents.json` | — Pending |

---
*Last updated: 2026-12-10 after project initialization*
