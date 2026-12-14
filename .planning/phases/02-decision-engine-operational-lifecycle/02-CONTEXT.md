# Phase 2: Decision Engine & Operational Lifecycle - Context

**Gathered:** 2026-12-10
**Status:** Ready for execution
**Source:** Derived from `rescuegrid_agentic_build_plan.md` & `AGENTS.md`

<domain>
## Phase Boundary

Deliver the complete intelligence, operational lifecycle, responder roster, audit log, and REST APIs (leaving Phase 3 `dashboard.html`/`dashboard.js` frontend for later):
- Pure C++ `priority_engine` (`P0`–`P3` + explainable `priority_reasons[]`, keeping `confidence` separate from `severity`)
- Pure C++ `duplicate_detector` (normalized `area` + `landmark`, flagging `possible_duplicate_of` or `related_ids` non-destructively)
- `AuditLogManager` (`/audit.jsonl` capped at 100 entries with atomic compaction)
- `IncidentManager` lifecycle state machine (`RECEIVED` -> `REVIEWED` -> `ASSIGNED` -> `IN_PROGRESS` -> `RESOLVED`), responder roster (`Team Alpha`, `Team Bravo`, `Medical Unit 1`), non-destructive merge, and priority+age sorting
- Extended `HttpServerManager` REST endpoints (`GET /api/incidents/:id`, `PATCH /api/incidents/:id/status`, `POST /api/incidents/:id/assign`, `POST /api/incidents/:id/merge`, `POST /api/incidents/:id/verify`, `GET /api/responders`, `GET /api/audit`) plus extended `foxblock/esp-captive-portal` probes and NVS `coordinator_pin`
- Unity unit tests in `test/test_priority/` and `test/test_duplicate/`

</domain>
