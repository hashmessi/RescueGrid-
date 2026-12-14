# RESCUEGRID — Agentic Build Plan & Open-Source Blueprint

> **Target Hardware:** 30-pin ESP32 DEVKITV1 (`ESP32-WROOM-32`, 4 MB Flash, 520 KB SRAM, CP2102 USB-UART, AMS1117 3.3V)
> **Build Window:** 72 Hours (3 Days)
> **Execution Mode:** Offline-First (Zero Cloud, Zero Internet, Zero External CDNs)
> **Intended Reader:** AI Coding Agent (Cursor, Windsurf, Claude Code, Antigravity) + Human Lead

---

## 0. Open-Source Research & Reusable Components (Build Faster, Don't Reinvent)

Before writing custom code, leverage these battle-tested open-source ESP32 libraries and architectural patterns directly in `platformio.ini` and `firmware/src/`:

| Need in RESCUEGRID | Open-Source Library / Pattern | Why Use It Directly |
| :--- | :--- | :--- |
| **Concurrent REST API + Static UI** | `ESP32Async/ESPAsyncWebServer` + `ESP32Async/AsyncTCP` | Unlike the blocking stock `WebServer`, this handles multiple victim phones + coordinator dashboard polling concurrently without freezing the loop. Supports `serveStatic("/", LittleFS, "/")` out of the box. |
| **Auto-Popup SOS Portal (No IP Typing)** | `DNSServer` (built-in) + `foxblock/esp-captive-portal` route pattern | Intercepts OS connectivity checks (`/generate_204`, `/hotspot-detect.html`, `/connecttest.txt`, `/canonical.html`) and redirects all HTTP requests to `192.168.4.1/`. Victims connect to Wi-Fi and the SOS form opens automatically. |
| **JSON API & Disk Serialization** | `bblanchon/ArduinoJson` (`^7.2.0`) | Streams JSON directly to/from `LittleFS` files (`serializeJson(doc, file)`) with minimal RAM overhead, avoiding Arduino `String` heap fragmentation. |
| **Crash-Safe Counters & Boot Tracking** | `Preferences` (ESP32 NVS, built-in) | Persists `next_incident_id`, `boot_count`, and `coordinator_pin` in non-volatile flash so IDs (`INC-0001`) never collide after a power cycle. |
| **Persistent Incident Store** | `LittleFS` (built-in) + Atomic Temp-File Rename Pattern | Write updated state to `/data/incidents.tmp`, flush/close, then `LittleFS.rename("/data/incidents.tmp", "/data/incidents.json")`. Guarantees a mid-write USB unplug never corrupts existing SOS records. |
| **Fast Logic Verification** | PlatformIO `native` test environment (pure C++ core) | Keep `priority_engine` and `duplicate_detector` free of `<Arduino.h>` dependencies so `pio test -e native` verifies all P0–P3 rules and duplicate cases on your laptop in < 2 seconds. |

---

## 1. Agent Operating Rules & Hardware Constraints

Any AI agent executing this plan **MUST** obey these invariants:

1. **Strict Offline-First:** Never import external CDNs (no Tailwind CDN, Google Fonts, Bootstrap CDN, or external JS). All CSS/JS must be inline or served locally from `data/`.
2. **Board Config (`platformio.ini`):**
   - `platform = espressif32`
   - `board = esp32doit-devkit-v1`
   - `framework = arduino`
   - `board_build.filesystem = littlefs`
   - `monitor_speed = 115200`
3. **SoftAP Capacity:** Explicitly configure `WiFi.softAP(SSID, PASS, 1, 0, 8)` to allow up to 8 concurrent stations (default is 4).
4. **Memory Hygiene:** Cap active in-memory incidents at `MAX_INCIDENTS = 60` (configurable). Use fixed-size buffers or bounded `std::string` / `ArduinoJson` documents; never grow unbounded `String` concatenations in loops.
5. **Honest Timekeeping:** Never fabricate wall-clock dates. Store `created_at_ms = millis()` alongside `boot_epoch = boot_count`, and display relative age (`+2m 15s ago` or `Prior boot #2`).
6. **Explainable Priority & Non-Destructive Duplicates:**
   - Every priority output (`P0`–`P3`) must include an array of human-readable `priority_reasons`.
   - Suspected duplicates are **linked** (`parent_id` / `related_ids`), never silently deleted.

---

## 2. Target Repository Structure

```text
RESCUEGRID/
├── platformio.ini
├── firmware/
│   └── src/
│       ├── main.cpp
│       ├── config.h
│       ├── models/
│       │   └── incident.h
│       ├── network/
│       │   ├── wifi_ap.h / .cpp
│       │   └── http_server.h / .cpp
│       ├── incidents/
│       │   ├── priority_engine.h / .cpp      # Pure C++ (unit-testable)
│       │   ├── duplicate_detector.h / .cpp   # Pure C++ (unit-testable)
│       │   └── incident_manager.h / .cpp
│       └── storage/
│           ├── persistence.h / .cpp
│           └── audit_log.h / .cpp
├── data/
│   ├── index.html          # Victim SOS Portal (mobile-first, large tap targets)
│   ├── dashboard.html      # Coordinator Command Center
│   ├── css/
│   │   └── app.css         # Shared lightweight offline styles
│   └── js/
│       ├── sos.js          # Victim form + idempotency token
│       └── dashboard.js    # Polling, triage queue, assignment, merge UI
└── test/
    ├── test_priority/
    │   └── test_priority.cpp
    └── test_duplicate/
        └── test_duplicate.cpp
```

---

## 3. Core Data Schema & REST API Contract

### Incident JSON Schema
```json
{
  "id": "INC-0001",
  "client_token": "uuid-or-random-from-phone",
  "reporter_name": "Optional Alias",
  "location": {
    "area": "Block C",
    "landmark": "2nd Floor"
  },
  "category": "TRAPPED",
  "people_affected": 3,
  "vulnerability": ["ELDERLY"],
  "immediate_danger": true,
  "description": "Water entering the house",
  "severity": "P0",
  "priority_reasons": [
    "Immediate danger reported",
    "Vulnerable person: ELDERLY",
    "3 people affected"
  ],
  "confidence": "UNVERIFIED",
  "status": "RECEIVED",
  "assigned_team": null,
  "parent_id": null,
  "possible_duplicate_of": null,
  "resolution_notes": "",
  "boot_epoch": 1,
  "created_at_ms": 125000,
  "updated_at_ms": 125000
}
```

### REST API Endpoints
| Method | Endpoint | Purpose |
| :--- | :--- | :--- |
| `GET` | `/` | Serve `data/index.html` (Victim SOS Portal) |
| `GET` | `/dashboard` | Serve `data/dashboard.html` (Coordinator Dashboard) |
| `POST` | `/api/incidents` | Create SOS (runs idempotency check, priority engine, duplicate detector, atomic save) |
| `GET` | `/api/incidents` | Return all incidents sorted by Priority (`P0`→`P3`) then age |
| `GET` | `/api/incidents/:id` | Return single incident + linked reports |
| `PATCH` | `/api/incidents/:id/status` | Validate lifecycle transition (`RECEIVED`→`REVIEWED`→`ASSIGNED`→`IN_PROGRESS`→`RESOLVED`) |
| `POST` | `/api/incidents/:id/assign` | Assign or reassign responder team + record timestamp |
| `POST` | `/api/incidents/:id/merge` | Link suspected duplicate to a parent incident (non-destructive) |
| `GET` | `/api/system` | Return `boot_count`, `uptime_ms`, `free_heap`, `littlefs_used`, `connected_clients`, `incident_count` |
| `GET` | `/api/audit` | Return recent audit trail entries |

---

## 4. Phased Agentic Execution Plan (72-Hour Sprint)

Execute strictly in order. **Do not advance to the next phase until the current phase's Gate passes.**

### Phase 1 (Day 1 — Hours 0–12): Offline Transaction Pipeline (Milestone 1)
**Goal:** A phone connects to `RESCUEGRID` Wi-Fi, submits an SOS with zero internet, and the record survives an ESP32 power cycle.

* **Task 1.1 — Project Scaffold:** Create `platformio.ini` with `ESPAsyncWebServer`, `AsyncTCP`, and `ArduinoJson`. Configure `board_build.filesystem = littlefs` and `[env:native]` for unit tests.
* **Task 1.2 — SoftAP + Captive Portal (`wifi_ap.cpp`):** Start SoftAP (`SSID: RESCUEGRID-SOS`, `PASS: rescue2026`, `max_connection: 8`) at `192.168.4.1` and start `DNSServer` wildcard redirect on port 53.
* **Task 1.3 — Atomic Persistence (`persistence.cpp`):**
  - Use `Preferences` namespace `"rescuegrid"` to increment `boot_count` on startup and manage `next_id`.
  - Load `/incidents.json` from `LittleFS` into RAM on boot.
  - Implement atomic save (`write /incidents.tmp` → `rename /incidents.json`).
* **Task 1.4 — Minimal REST API & Mobile SOS Form (`http_server.cpp`, `data/index.html`, `data/js/sos.js`):**
  - Build `POST /api/incidents` and `GET /api/incidents`.
  - Build a clean, high-contrast, large-button mobile form with a client-generated `client_token` to prevent accidental double-taps from creating duplicate records.
* **Phase 1 Gate (Verification):**
  1. `pio run --target uploadfs && pio run --target upload` succeeds.
  2. Connect 2 phones (airplane mode + Wi-Fi on) to `RESCUEGRID-SOS`.
  3. Submit 2 SOS requests → verify both appear in `GET /api/incidents`.
  4. Unplug USB, plug back in → verify both records are still returned and `boot_count` incremented.

---

### Phase 2 (Day 2 — Hours 12–36): Decision Engine & Operational Lifecycle
**Goal:** Transform the raw form receiver into an intelligent triage and coordination engine.

* **Task 2.1 — Explainable Priority Engine (`priority_engine.cpp`):**
  - Pure C++ function `evaluatePriority(const Incident& inc)` returning `{severity, priority_reasons[]}`.
  - Rules:
    - **P0 (Critical):** `immediate_danger == true` OR `category == "MEDICAL"` OR (`category == "TRAPPED"` AND has vulnerability).
    - **P1 (High):** `category == "TRAPPED"` OR `vulnerability` non-empty OR `people_affected >= 4`.
    - **P2 (Medium):** `category == "FLOODED"` OR `people_affected >= 2`.
    - **P3 (Low):** All other non-urgent/info requests.
  - Keep `confidence` (`UNVERIFIED` / `VERIFIED`) strictly separate from `severity` so unverified P0s are never downgraded.
* **Task 2.2 — Duplicate Incident Intelligence (`duplicate_detector.cpp`):**
  - Pure C++ normalization (lowercase, strip punctuation/extra spaces) on `area` + `landmark`.
  - Compare incoming SOS against active (`status != RESOLVED`) incidents:
    - Same normalized location + same category → flag `possible_duplicate_of = existing.id`.
    - Same normalized location + different category → flag as `related_incident` (distinct emergency at same building).
* **Task 2.3 — Lifecycle, Responders & Audit Log (`incident_manager.cpp`, `audit_log.cpp`):**
  - Enforce valid state machine transitions (`RECEIVED` → `REVIEWED` → `ASSIGNED` → `IN_PROGRESS` → `RESOLVED`).
  - Add in-memory/persisted responder roster (`Team Alpha`, `Team Bravo`, `Medical Unit 1`) with availability tracking.
  - Append every state change, assignment, and merge to `/audit.jsonl` (capped ring buffer / last 100 events).
* **Phase 2 Gate (Verification):**
  1. Run `pio test -e native` → 100% pass on priority rules and duplicate detection test cases.
  2. Verify via `curl` or browser that invalid lifecycle jumps (e.g., `RECEIVED` → `RESOLVED` without assignment/review if restricted) return `400 Bad Request`.
  3. Verify `POST /api/incidents/:id/merge` links reports without deleting the child record.

---

### Phase 3 (Day 3 — Hours 36–60): Coordinator Command Dashboard
**Goal:** Build a crisp, zero-dependency, expo-ready command center at `http://192.168.4.1/dashboard`.

* **Task 3.1 — Priority Queue View (`dashboard.html`, `dashboard.js`):**
  - Poll `GET /api/incidents` and `GET /api/system` every 3 seconds.
  - Render color-coded cards (`P0` Red, `P1` Orange, `P2` Yellow, `P3` Blue) sorted by severity then age.
  - Display **Why Prioritized?** bullet list + `UNVERIFIED` badge with one-click **Verify** button.
* **Task 3.2 — Duplicate & Relationship UI:**
  - Highlight flagged duplicates with a **"Possible Duplicate of INC-XXXX"** banner and a one-click **Link to Parent** button.
  - Show linked child reports expandable under the parent card.
* **Task 3.3 — Responder Assignment & System Health Bar:**
  - Top status bar showing: `OFFLINE MODE ACTIVE`, `Connected Clients`, `Boot #`, `Uptime`, `Free Heap`, and `Flash Storage %`.
  - One-click responder assignment dropdown + status progression buttons + resolution notes modal.
* **Phase 3 Gate (Verification):**
  1. Open `/dashboard` on Coordinator Laptop while 2 phones submit SOS requests.
  2. Dashboard updates automatically within 3 seconds with zero console errors and zero external network requests (verify in DevTools Network tab).

---

### Phase 4 (Day 3 — Hours 60–72): Stress Testing & Expo Demo Rehearsal
**Goal:** Prove engineering credibility with measurable test results.

* **Task 4.1 — Automated Stress & Recovery Test:**
  - Run a local Python script (connected to `RESCUEGRID-SOS`) that fires 50–100 sequential/concurrent `POST /api/incidents` requests and measures median latency (target `< 1000 ms`) and zero dropped records.
  - Test **Resilience & Recovery Mode**: Unplug ESP32 mid-demo, reconnect, confirm all incidents, assignments, and audit logs restore cleanly.
* **Task 4.2 — Expo Demo Script (Urban Flood Scenario):**
  1. Show Coordinator Laptop + 2 Phones connected strictly to `RESCUEGRID-SOS` (Wi-Fi only, no internet).
  2. Phone 1 submits: *Block A, 2nd Floor — Trapped, 2 people*.
  3. Phone 2 submits: *Block A, 2nd Floor — Trapped, 2 people* → Dashboard flags **Possible Duplicate**.
  4. Phone 1 submits: *Block C, 2nd Floor — Trapped, 3 people, Elderly, Immediate Danger* → Dashboard jumps it to **P0 Critical** with visible reasoning.
  5. Coordinator verifies P0, assigns **Team Alpha**, moves to **In Progress**, then **Resolved**.
  6. **Mic-drop test:** Unplug ESP32 power, plug back in, refresh `/dashboard` → entire operational state and audit trail survive intact (`Boot #N+1`).