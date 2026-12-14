---
phase: 02-decision-engine-operational-lifecycle
plan: 01
subsystem: triage
tags: [priority-engine, duplicate-detector, pure-cpp, unity-tests]
provides:
  - Pure C++17 PriorityEngine::evaluatePriority (P0-P3 + explainable reasons)
  - Pure C++17 DuplicateDetector::detectDuplicate (location normalization, duplicate & related linking)
  - Unity unit test suites (22 tests total)
affects: [02-02, 02-03, phase-03]
tech-stack:
  added: [Unity@2.6.1]
  patterns: [pure-cpp-domain-engine, non-destructive-duplicate-linking]
key-files:
  created:
    - firmware/src/incidents/priority_engine.h
    - firmware/src/incidents/priority_engine.cpp
    - firmware/src/incidents/duplicate_detector.h
    - firmware/src/incidents/duplicate_detector.cpp
    - test/test_priority/test_priority.cpp
    - test/test_duplicate/test_duplicate.cpp
  modified:
    - firmware/src/models/incident.h
    - firmware/src/models/incident_json.h
key-decisions:
  - Verified native Unity tests via MSVC 2022 C++17 (/W4) due to absence of g++/clang on PATH
duration: 6min
completed: 2026-12-10
---

# Phase 2 Plan 01: Pure C++ Priority & Duplicate Engines Summary

**Implemented zero-Arduino `PriorityEngine` and `DuplicateDetector` verified by 22 passing native Unity unit tests.**

## Accomplishments
- Implemented `P0`–`P3` deterministic triage rules with accumulated `priority_reasons[]` and strict separation of `confidence` from `severity`.
- Implemented location normalization (`area` + `landmark`) flagging `possible_duplicate_of` and cross-category `related_ids` without deleting records.
- Verified 12/12 priority tests and 10/10 duplicate tests passing with 0 failures via MSVC `/std:c++17 /W4`.
