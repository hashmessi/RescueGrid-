# Phase 1: Offline Transaction Pipeline - Research

**Researched:** 2026-12-10
**Domain:** ESP32 Arduino Core 3.x (`espressif32 @ 8.0.0`), `ESPAsyncWebServer @ ^3.12.1`, `ArduinoJson @ ^7.4.3`, `LittleFS`, `Preferences`, `DNSServer`
**Confidence:** HIGH (verified against installed PlatformIO toolchain and package versions)

## Summary

The target environment uses PlatformIO Core 6.2.0 (`espressif32 @ 8.0.0`, `framework-arduinoespressif32 @ 4.30312.261024`, Xtensa GCC 14.2.0) with `esp32async/AsyncTCP @ ^3.6.1`, `esp32async/ESPAsyncWebServer @ ^3.12.1`, and `bblanchon/ArduinoJson @ ^7.4.3`.

Key technical risks for Phase 1 and their verified mitigations:
1. **ESP32 `LittleFS.rename()` semantics:** On ESP32 VFS (`LittleFS`), renaming `/incidents.tmp` over an existing `/incidents.json` can fail if the destination file already exists (`EEXIST` depending on IDF VFS layer). Mitigation: write & close `/incidents.tmp`, verify file size > 0, `if (LittleFS.exists(INCIDENTS_FILE)) { LittleFS.remove(INCIDENTS_FILE); }`, then `LittleFS.rename(INCIDENTS_TMP_FILE, INCIDENTS_FILE)` — and on boot, if `/incidents.json` is missing/corrupt while `/incidents.tmp` exists, recover from `/incidents.tmp`.
2. **AsyncWebServer chunked POST body:** `AsyncWebServer::on("/api/incidents", HTTP_POST, onRequest, nullptr, onBody)` invokes `onBody(request, data, len, index, total)` potentially across multiple TCP packets. Mitigation: store a bounded `std::string*` on `request->_tempObject` (allocated when `index == 0`, rejected with `413` if `total > MAX_HTTP_BODY_BYTES`), append chunks, and process inside `onBody` only when `index + len == total` (or in `onRequest` once body is complete), freeing `_tempObject` deterministically. Note: in `ESPAsyncWebServer`, `onRequest` runs AFTER all `onBody` chunks finish, so accumulating in `onBody` and parsing/responding in `onRequest` guarantees single-point cleanup and zero dangling responses!
3. **AsyncWebServer flash blocking & concurrency:** Avoid calling `delay()` or `yield()` inside request handlers. Keep JSON serialization compact (`ArduinoJson` v7 `JsonDocument`, no `DynamicJsonDocument` deprecated in v7) and serialize directly to `File` (`serializeJson(doc, file)`), keeping `LittleFS` atomic saves fast. Guard shared `IncidentManager` state with a lightweight `SemaphoreHandle_t` mutex (or ensure all mutations occur safely without concurrent corruption between AsyncTCP task on Core 1 and `loop()` on Core 1).
4. **Pure C++ separation (`models/incident.h`):** Keeping `firmware/src/models/incident.h` strictly standard C++ (`<cstdint>`, `<string>`, `<vector>`) with zero `<Arduino.h>` enables `[env:native]` compilation in Phase 2 with zero refactoring.
5. **`CORE_DEBUG_LEVEL` macro redefinition warning:** Passing `-UCORE_DEBUG_LEVEL` before `-DCORE_DEBUG_LEVEL=3` in `platformio.ini` avoids compiler macro redefinition warnings on `espressif32 @ 8.0.0`.

## Standard Stack

| Component | Package / Header | Purpose |
|-----------|------------------|---------|
| SoftAP + Captive DNS | `<WiFi.h>`, `<DNSServer.h>` (built-in) | SoftAP (`max_connection=8`) + wildcard DNS `*` -> `192.168.4.1` |
| HTTP + Static Files | `ESPAsyncWebServer.h`, `AsyncTCP.h` | Concurrent REST API + `serveStatic("/", LittleFS, "/")` |
| JSON | `ArduinoJson.h` (`v7.4.x`) | `JsonDocument`, `deserializeJson`, `serializeJson` |
| NVS & Flash FS | `<Preferences.h>`, `<LittleFS.h>` | Boot/ID counters + atomic JSON persistence |

## Architecture Patterns

- `firmware/src/config.h`: Central constants (SSID, passphrase, channel, max stations, IP, file paths, limits).
- `firmware/src/models/incident.h`: Pure C++ `Incident` struct, `IncidentLocation` struct, and helper enums/constants.
- `firmware/src/network/wifi_ap.h/.cpp`: `WifiApManager` owning `DNSServer`, `begin()`, `processDns()`, `getConnectedClients()`.
- `firmware/src/storage/persistence.h/.cpp`: `PersistenceManager` owning `Preferences` (`boot_count`, `next_id`) and `LittleFS` atomic load/save/recovery.
- `firmware/src/incidents/incident_manager.h/.cpp`: Phase 1 core coordinator holding `std::vector<Incident>`, idempotency lookup by `client_token`, `createIncident()`, JSON serialization helpers, backed by `PersistenceManager`.
- `firmware/src/network/http_server.h/.cpp`: `HttpServerManager` owning `AsyncWebServer`, captive portal routes, `/api/incidents` (`GET`, `POST`), `/api/system` (`GET`), and `serveStatic` for `data/`.
- `data/`: `index.html`, `css/app.css`, `js/sos.js` (zero external assets).
