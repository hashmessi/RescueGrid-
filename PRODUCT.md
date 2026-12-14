# RESCUEGRID — Product Specification

## Purpose & Mechanism
RESCUEGRID is an offline-first disaster intake and emergency triage system running directly on an ESP32 DEVKITV1 Wi-Fi SoftAP (`RESCUEGRID-SOS` at `192.168.4.1`). Zero internet, cellular coverage, external CDNs, or cloud databases are required.

## Users & Jobs
- **Affected Residents / Victims (`/`):** Connect to local Wi-Fi (including captive portal auto-redirect) and submit structured SOS reports with idempotent retry tokens (`client_token`) so unstable Wi-Fi retries never duplicate records.
- **Rescue Coordinators (`/dashboard`):** Triage prioritized incidents (`P0`–`P3` with explainable `priority_reasons`), verify reports, dispatch available field teams (`Team Alpha`, `Team Bravo`, `Medical Unit 1`), link suspected duplicates non-destructively, advance incident lifecycle (`RECEIVED -> REVIEWED -> ASSIGNED -> IN_PROGRESS -> RESOLVED`), and monitor ESP32 hardware health and audit logs.

## Platform & Stack
- **Platform:** Web UI served from ESP32 LittleFS (`data/`).
- **Stack:** Zero-dependency semantic HTML5, CSS custom properties, and vanilla ES5/ES6 JavaScript (`data/index.html`, `data/dashboard.html`, `data/css/app.css`, `data/js/sos.js`, `data/js/dashboard.js`) backed by `ESPAsyncWebServer` + `ArduinoJson` v7 + `LittleFS` atomic write-and-rename + `Preferences` (NVS).

## Binding Constraints
- Strict 100% offline execution: zero external fonts, scripts, stylesheets, or network requests.
- Honest timekeeping via boot epoch (`boot_count`) and relative elapsed `millis()` (no fabricated wall-clock dates).
- Non-destructive duplicate linking (`parent_id`, `possible_duplicate_of`, `related_ids`).
- Strict lifecycle state transitions enforced by `IncidentManager`.
