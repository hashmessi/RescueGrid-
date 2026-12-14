#!/usr/bin/env python3
"""
RESCUEGRID Offline Hardware Verification & Stress Harness.

Zero external pip dependencies (Python 3 standard library only).
Modes:
  - smoke:    Verifies system health, SOS creation, client_token idempotency,
              duplicate/related detection, lifecycle enforcement, verify, assign,
              merge, responders, and audit trail endpoints.
  - stress:   Fires concurrent/sequential POST /api/incidents requests, tracks
              latency percentiles, handles MAX_INCIDENTS=60 (HTTP 507) cleanly,
              and verifies zero dropped records and median latency < 1000 ms.
  - recovery: Snapshots incident IDs + boot_count before power loss and
              verifies survival + incremented boot_count after power cycle.
"""

import argparse
import concurrent.futures
import json
import pathlib
import statistics
import sys
import time
import urllib.error
import urllib.request
import uuid


class RequestFailure(Exception):
    """Raised when an HTTP request fails at transport/socket layer."""


def http_request(base_url, method, path, payload=None, timeout=10.0):
    """Send an HTTP request and return (status_code, json_or_none, raw_text, latency_ms)."""
    url = f"{base_url.rstrip('/')}{path}"
    headers = {"Accept": "application/json"}
    data = None
    if payload is not None:
        data = json.dumps(payload).encode("utf-8")
        headers["Content-Type"] = "application/json"

    req = urllib.request.Request(url, data=data, headers=headers, method=method)
    start = time.perf_counter()
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            raw = resp.read().decode("utf-8", errors="replace")
            latency_ms = (time.perf_counter() - start) * 1000.0
            parsed = _try_parse_json(raw)
            return resp.status, parsed, raw, latency_ms
    except urllib.error.HTTPError as exc:
        raw = exc.read().decode("utf-8", errors="replace")
        latency_ms = (time.perf_counter() - start) * 1000.0
        parsed = _try_parse_json(raw)
        return exc.code, parsed, raw, latency_ms
    except urllib.error.URLError as exc:
        latency_ms = (time.perf_counter() - start) * 1000.0
        raise RequestFailure(f"{method} {path} failed after {latency_ms:.1f}ms: {exc.reason}") from exc
    except OSError as exc:
        latency_ms = (time.perf_counter() - start) * 1000.0
        raise RequestFailure(f"{method} {path} socket error after {latency_ms:.1f}ms: {exc}") from exc


def _try_parse_json(raw):
    if not raw:
        return None
    try:
        return json.loads(raw)
    except json.JSONDecodeError:
        return None


def _extract_incident(data):
    if isinstance(data, dict) and isinstance(data.get("incident"), dict):
        return data["incident"]
    return data if isinstance(data, dict) else {}


def _assert(cond, message):
    if not cond:
        raise AssertionError(message)


def _step(name, fn):
    try:
        detail = fn()
        suffix = f" ({detail})" if detail else ""
        print(f"[PASS] {name}{suffix}")
    except (AssertionError, RequestFailure) as exc:
        print(f"[FAIL] {name}: {exc}")
        raise


def run_smoke(base_url, timeout):
    """Run end-to-end API smoke and lifecycle verification."""
    print(f"=== RESCUEGRID SMOKE TEST ({base_url}) ===")
    run_tag = uuid.uuid4().hex[:8]
    area = f"Smoke Sector {run_tag}"
    landmark = "Building 1 Floor 2"
    state = {}

    def check_system():
        code, data, raw, ms = http_request(base_url, "GET", "/api/system", timeout=timeout)
        _assert(code == 200, f"expected 200, got {code}: {raw}")
        _assert(isinstance(data, dict), "response is not JSON object")
        _assert("boot_count" in data, f"missing boot_count in {data}")
        _assert("incident_count" in data, f"missing incident_count in {data}")
        max_inc = data.get("max_incidents", 60)
        cur_inc = data["incident_count"]
        _assert(
            cur_inc + 3 <= max_inc,
            f"need at least 3 free incident slots (current={cur_inc}, max={max_inc})",
        )
        return f"boot={data['boot_count']}, incidents={cur_inc}/{max_inc}, {ms:.1f}ms"

    _step("GET /api/system", check_system)

    token_a = f"smoke-{run_tag}-a"
    payload_a = {
        "client_token": token_a,
        "reporter_name": "Smoke Tester A",
        "location": {"area": area, "landmark": landmark},
        "category": "TRAPPED",
        "people_affected": 3,
        "vulnerability": ["ELDERLY"],
        "immediate_danger": True,
        "description": "Smoke test primary trapped SOS",
    }

    def create_primary():
        code, data, raw, ms = http_request(base_url, "POST", "/api/incidents", payload_a, timeout)
        _assert(code == 201, f"expected 201, got {code}: {raw}")
        _assert(isinstance(data, dict) and data.get("duplicate_token") is False, f"bad flag: {data}")
        inc = _extract_incident(data)
        inc_id = inc.get("id", "")
        _assert(inc_id.startswith("INC-"), f"unexpected incident id: {inc_id}")
        _assert(inc.get("severity") == "P0", f"expected P0, got {inc.get('severity')}")
        _assert(inc.get("status") == "RECEIVED", f"expected RECEIVED, got {inc.get('status')}")
        state["id_a"] = inc_id
        return f"{inc_id} P0 in {ms:.1f}ms"

    _step("POST /api/incidents (create 201)", create_primary)

    def retry_idempotent():
        code, data, raw, ms = http_request(base_url, "POST", "/api/incidents", payload_a, timeout)
        _assert(code == 200, f"expected 200 on duplicate token, got {code}: {raw}")
        _assert(data.get("duplicate_token") is True, f"expected duplicate_token==true, got {data}")
        inc = _extract_incident(data)
        _assert(inc.get("id") == state["id_a"], f"id mismatch: {inc.get('id')} != {state['id_a']}")
        return f"{state['id_a']} deduped in {ms:.1f}ms"

    _step("POST /api/incidents (client_token retry 200)", retry_idempotent)

    def create_duplicate_and_related():
        payload_dup = {
            "client_token": f"smoke-{run_tag}-b",
            "reporter_name": "Smoke Tester B",
            "location": {"area": area, "landmark": landmark},
            "category": "TRAPPED",
            "people_affected": 2,
            "vulnerability": [],
            "immediate_danger": False,
            "description": "Duplicate location + category report",
        }
        code, data, raw, _ = http_request(base_url, "POST", "/api/incidents", payload_dup, timeout)
        _assert(code == 201, f"expected 201 for duplicate-flagged report, got {code}: {raw}")
        inc_b = _extract_incident(data)
        state["id_b"] = inc_b.get("id", "")
        _assert(state["id_b"] and state["id_b"] != state["id_a"], "duplicate report reused primary id")
        _assert(
            inc_b.get("possible_duplicate_of") == state["id_a"],
            f"expected possible_duplicate_of={state['id_a']}, got {inc_b.get('possible_duplicate_of')}",
        )

        payload_rel = {
            "client_token": f"smoke-{run_tag}-c",
            "reporter_name": "Smoke Tester C",
            "location": {"area": area, "landmark": landmark},
            "category": "MEDICAL",
            "people_affected": 1,
            "vulnerability": [],
            "immediate_danger": False,
            "description": "Related medical report at same building",
        }
        code_r, data_r, raw_r, _ = http_request(base_url, "POST", "/api/incidents", payload_rel, timeout)
        _assert(code_r == 201, f"expected 201 for related report, got {code_r}: {raw_r}")
        inc_c = _extract_incident(data_r)
        state["id_c"] = inc_c.get("id", "")
        related_ids = inc_c.get("related_ids") or []
        _assert(
            state["id_a"] in related_ids or state["id_b"] in related_ids,
            f"expected {state['id_a']} or {state['id_b']} in related_ids, got {related_ids}",
        )
        return f"dup={state['id_b']}->{state['id_a']}, related={state['id_c']}->{related_ids}"

    _step("Duplicate & related detection", create_duplicate_and_related)

    def invalid_jump():
        code, data, raw, _ = http_request(
            base_url,
            "PATCH",
            f"/api/incidents/{state['id_a']}/status",
            {"status": "RESOLVED"},
            timeout,
        )
        _assert(code == 400, f"expected 400 on RECEIVED->RESOLVED, got {code}: {raw}")
        return f"rejected with 400 ({data.get('error', '') if isinstance(data, dict) else raw})"

    _step("PATCH status invalid jump RECEIVED->RESOLVED (400)", invalid_jump)

    def verify_incident():
        code, data, raw, _ = http_request(
            base_url,
            "POST",
            f"/api/incidents/{state['id_a']}/verify",
            {},
            timeout,
        )
        _assert(code == 200, f"expected 200 on verify, got {code}: {raw}")
        inc = _extract_incident(data)
        _assert(inc.get("confidence") == "VERIFIED", f"expected VERIFIED, got {inc.get('confidence')}")
        return f"{state['id_a']} VERIFIED"

    _step("POST /api/incidents/:id/verify", verify_incident)

    def mark_reviewed():
        code, data, raw, _ = http_request(
            base_url,
            "PATCH",
            f"/api/incidents/{state['id_a']}/status",
            {"status": "REVIEWED"},
            timeout,
        )
        _assert(code == 200, f"expected 200 on RECEIVED->REVIEWED, got {code}: {raw}")
        inc = _extract_incident(data)
        _assert(inc.get("status") == "REVIEWED", f"expected REVIEWED, got {inc.get('status')}")
        return "RECEIVED -> REVIEWED"

    _step("PATCH /api/incidents/:id/status (RECEIVED->REVIEWED)", mark_reviewed)

    def assign_team():
        code, data, raw, _ = http_request(
            base_url,
            "POST",
            f"/api/incidents/{state['id_a']}/assign",
            {"assigned_team": "Team Alpha"},
            timeout,
        )
        _assert(code == 200, f"expected 200 on assign, got {code}: {raw}")
        inc = _extract_incident(data)
        _assert(inc.get("assigned_team") == "Team Alpha", f"expected Team Alpha, got {inc.get('assigned_team')}")
        _assert(inc.get("status") == "ASSIGNED", f"expected ASSIGNED, got {inc.get('status')}")
        return "assigned Team Alpha"

    _step("POST /api/incidents/:id/assign", assign_team)

    def progress_and_resolve():
        code1, data1, raw1, _ = http_request(
            base_url,
            "PATCH",
            f"/api/incidents/{state['id_a']}/status",
            {"status": "IN_PROGRESS"},
            timeout,
        )
        _assert(code1 == 200, f"expected 200 on ASSIGNED->IN_PROGRESS, got {code1}: {raw1}")
        _assert(_extract_incident(data1).get("status") == "IN_PROGRESS", "status not IN_PROGRESS")

        code2, data2, raw2, _ = http_request(
            base_url,
            "PATCH",
            f"/api/incidents/{state['id_a']}/status",
            {"status": "RESOLVED", "resolution_notes": "Smoke test resolved"},
            timeout,
        )
        _assert(code2 == 200, f"expected 200 on IN_PROGRESS->RESOLVED, got {code2}: {raw2}")
        inc2 = _extract_incident(data2)
        _assert(inc2.get("status") == "RESOLVED", "status not RESOLVED")
        return "ASSIGNED -> IN_PROGRESS -> RESOLVED"

    _step("PATCH /api/incidents/:id/status (ASSIGNED->IN_PROGRESS->RESOLVED)", progress_and_resolve)

    def merge_duplicate():
        code, data, raw, _ = http_request(
            base_url,
            "POST",
            f"/api/incidents/{state['id_b']}/merge",
            {"parent_id": state["id_a"]},
            timeout,
        )
        _assert(code == 200, f"expected 200 on merge, got {code}: {raw}")
        inc = _extract_incident(data)
        _assert(inc.get("parent_id") == state["id_a"], f"expected parent_id={state['id_a']}, got {inc.get('parent_id')}")
        return f"{state['id_b']} -> {state['id_a']}"

    _step("POST /api/incidents/:id/merge", merge_duplicate)

    def get_detail():
        code, data, raw, _ = http_request(
            base_url,
            "GET",
            f"/api/incidents/{state['id_a']}",
            timeout=timeout,
        )
        _assert(code == 200, f"expected 200 on incident detail, got {code}: {raw}")
        inc = _extract_incident(data)
        _assert(inc.get("id") == state["id_a"], f"detail id mismatch: {inc.get('id')}")
        return f"fetched {state['id_a']}"

    _step("GET /api/incidents/:id", get_detail)

    def get_responders():
        code, data, raw, _ = http_request(base_url, "GET", "/api/responders", timeout=timeout)
        _assert(code == 200, f"expected 200 on responders, got {code}: {raw}")
        responders = data.get("responders") if isinstance(data, dict) else data
        _assert(isinstance(responders, list) and len(responders) > 0, f"empty responders: {data}")
        return f"{len(responders)} responders"

    _step("GET /api/responders", get_responders)

    def get_audit():
        code, data, raw, _ = http_request(base_url, "GET", "/api/audit", timeout=timeout)
        _assert(code == 200, f"expected 200 on audit, got {code}: {raw}")
        entries = data.get("entries") if isinstance(data, dict) else data
        _assert(isinstance(entries, list) and len(entries) > 0, f"empty audit log: {data}")
        matching = [e for e in entries if isinstance(e, dict) and e.get("incident_id") == state["id_a"]]
        _assert(len(matching) > 0, f"no audit entries found for {state['id_a']}")
        return f"{len(entries)} entries ({len(matching)} for {state['id_a']})"

    _step("GET /api/audit", get_audit)
    print("ALL SMOKE CHECKS PASSED.")
    return 0


def _percentile(sorted_values, pct):
    if not sorted_values:
        return 0.0
    idx = int(round((pct / 100.0) * (len(sorted_values) - 1)))
    idx = max(0, min(len(sorted_values) - 1, idx))
    return sorted_values[idx]


def run_stress(base_url, count, concurrency, timeout):
    """Fire `count` SOS creation requests and verify latency and persistence integrity."""
    print(
        f"=== RESCUEGRID STRESS TEST ({base_url}) | count={count}, concurrency={concurrency} ==="
    )
    if count <= 0:
        raise ValueError("--count must be >= 1")
    if concurrency <= 0:
        raise ValueError("--concurrency must be >= 1")

    code, sys_data, raw, _ = http_request(base_url, "GET", "/api/system", timeout=timeout)
    _assert(code == 200 and isinstance(sys_data, dict), f"GET /api/system failed ({code}): {raw}")
    initial_count = sys_data.get("incident_count", 0)
    max_incidents = sys_data.get("max_incidents", 60)
    print(f"Pre-stress state: incident_count={initial_count}/{max_incidents}, boot_count={sys_data.get('boot_count')}")

    run_tag = uuid.uuid4().hex[:8]

    def send_one(idx):
        payload = {
            "client_token": f"stress-{run_tag}-{idx}",
            "reporter_name": f"Stress User {idx}",
            "location": {
                "area": f"Stress Zone {run_tag}-{idx}",
                "landmark": f"Unit {idx}",
            },
            "category": ["TRAPPED", "MEDICAL", "FLOODED", "SUPPLIES", "OTHER"][idx % 5],
            "people_affected": (idx % 5) + 1,
            "vulnerability": ["ELDERLY"] if idx % 4 == 0 else [],
            "immediate_danger": (idx % 3 == 0),
            "description": f"Automated stress request #{idx}",
        }
        try:
            resp_code, resp_data, resp_raw, latency_ms = http_request(
                base_url, "POST", "/api/incidents", payload, timeout=timeout
            )
            inc_id = None
            if resp_code in (200, 201) and isinstance(resp_data, dict):
                inc_id = _extract_incident(resp_data).get("id")
            return {
                "idx": idx,
                "code": resp_code,
                "latency_ms": latency_ms,
                "id": inc_id,
                "error": None if resp_code in (200, 201, 507) else resp_raw,
            }
        except RequestFailure as exc:
            return {
                "idx": idx,
                "code": 0,
                "latency_ms": None,
                "id": None,
                "error": str(exc),
            }

    wall_start = time.perf_counter()
    results = []
    if concurrency == 1:
        for i in range(count):
            results.append(send_one(i))
    else:
        with concurrent.futures.ThreadPoolExecutor(max_workers=concurrency) as pool:
            futures = [pool.submit(send_one, i) for i in range(count)]
            for fut in concurrent.futures.as_completed(futures):
                results.append(fut.result())
    wall_elapsed_s = time.perf_counter() - wall_start

    latencies = sorted(r["latency_ms"] for r in results if r["latency_ms"] is not None)
    created_ids = [r["id"] for r in results if r["code"] == 201 and r["id"]]
    capacity_507 = [r for r in results if r["code"] == 507]
    unexpected_failures = [r for r in results if r["code"] not in (201, 507)]

    # Verify every 201-created incident is actually present in GET /api/incidents
    list_code, list_data, list_raw, _ = http_request(base_url, "GET", "/api/incidents", timeout=timeout)
    _assert(list_code == 200 and isinstance(list_data, dict), f"GET /api/incidents failed ({list_code}): {list_raw}")
    stored_ids = {inc.get("id") for inc in list_data.get("incidents", []) if isinstance(inc, dict)}
    dropped_ids = [inc_id for inc_id in created_ids if inc_id not in stored_ids]

    min_ms = min(latencies) if latencies else 0.0
    median_ms = statistics.median(latencies) if latencies else 0.0
    p95_ms = _percentile(latencies, 95)
    max_ms = max(latencies) if latencies else 0.0

    print("\n--- Stress Results ---")
    print(f"Total requests:    {count} in {wall_elapsed_s:.2f}s")
    print(f"Created (201):     {len(created_ids)}")
    print(f"Capacity cap (507):{len(capacity_507)}")
    print(f"Failures (5xx/net):{len(unexpected_failures)}")
    print(f"Dropped records:   {len(dropped_ids)}")
    print(
        f"Latency (ms):      min={min_ms:.1f} | median={median_ms:.1f} | "
        f"p95={p95_ms:.1f} | max={max_ms:.1f}"
    )

    if unexpected_failures:
        for fail in unexpected_failures[:5]:
            print(f"  Failure sample #{fail['idx']}: code={fail['code']} err={fail['error']}")
    if dropped_ids:
        print(f"  Dropped IDs sample: {dropped_ids[:5]}")

    _assert(len(unexpected_failures) == 0, f"{len(unexpected_failures)} requests failed unexpectedly")
    _assert(len(dropped_ids) == 0, f"{len(dropped_ids)} created incidents missing from GET /api/incidents")
    _assert(len(latencies) > 0, "no latency samples recorded")
    _assert(median_ms < 1000.0, f"median latency {median_ms:.1f}ms >= 1000ms target")

    print("STRESS BENCHMARK PASSED.")
    return 0


def run_recovery(base_url, save_state_path, verify_state_path, timeout):
    """Snapshot or verify incident & boot_count persistence across ESP32 power cycles."""
    if not save_state_path and not verify_state_path:
        print("Error: recovery mode requires --save-state <file> or --verify-state <file>", file=sys.stderr)
        return 2

    if save_state_path:
        print(f"=== RESCUEGRID RECOVERY: SAVE STATE ({base_url}) ===")
        sys_code, sys_data, sys_raw, _ = http_request(base_url, "GET", "/api/system", timeout=timeout)
        _assert(sys_code == 200 and isinstance(sys_data, dict), f"GET /api/system failed ({sys_code}): {sys_raw}")

        list_code, list_data, list_raw, _ = http_request(base_url, "GET", "/api/incidents", timeout=timeout)
        _assert(list_code == 200 and isinstance(list_data, dict), f"GET /api/incidents failed ({list_code}): {list_raw}")

        incidents = list_data.get("incidents", [])
        saved_ids = [inc["id"] for inc in incidents if isinstance(inc, dict) and "id" in inc]
        snapshot = {
            "boot_count": sys_data["boot_count"],
            "incident_count": len(saved_ids),
            "incident_ids": saved_ids,
            "saved_at_unix": time.time(),
        }

        out_path = pathlib.Path(save_state_path)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps(snapshot, indent=2), encoding="utf-8")
        print(
            f"[PASS] Saved snapshot to {out_path} "
            f"(boot_count={snapshot['boot_count']}, incidents={snapshot['incident_count']})"
        )

    if verify_state_path:
        print(f"=== RESCUEGRID RECOVERY: VERIFY STATE ({base_url}) ===")
        in_path = pathlib.Path(verify_state_path)
        _assert(in_path.exists(), f"snapshot file not found: {in_path}")
        snapshot = json.loads(in_path.read_text(encoding="utf-8"))

        sys_code, sys_data, sys_raw, _ = http_request(base_url, "GET", "/api/system", timeout=timeout)
        _assert(sys_code == 200 and isinstance(sys_data, dict), f"GET /api/system failed ({sys_code}): {sys_raw}")

        list_code, list_data, list_raw, _ = http_request(base_url, "GET", "/api/incidents", timeout=timeout)
        _assert(list_code == 200 and isinstance(list_data, dict), f"GET /api/incidents failed ({list_code}): {list_raw}")

        prev_boot = snapshot["boot_count"]
        cur_boot = sys_data["boot_count"]
        _assert(
            cur_boot > prev_boot,
            f"boot_count did not increment after power cycle (prev={prev_boot}, current={cur_boot})",
        )

        current_ids = {inc.get("id") for inc in list_data.get("incidents", []) if isinstance(inc, dict)}
        expected_ids = snapshot.get("incident_ids", [])
        missing_ids = [inc_id for inc_id in expected_ids if inc_id not in current_ids]
        _assert(
            len(missing_ids) == 0,
            f"{len(missing_ids)} saved incidents missing after reboot: {missing_ids}",
        )

        print(
            f"[PASS] Recovery verified: boot_count {prev_boot} -> {cur_boot}, "
            f"all {len(expected_ids)}/{len(expected_ids)} incidents survived."
        )

    return 0


def parse_args(argv=None):
    parser = argparse.ArgumentParser(
        description="RESCUEGRID zero-dependency hardware verification, stress, and recovery CLI"
    )
    parser.add_argument(
        "--base-url",
        default="http://192.168.4.1",
        help="Base URL of the ESP32 SoftAP server (default: http://192.168.4.1)",
    )
    parser.add_argument(
        "--mode",
        choices=["smoke", "stress", "recovery"],
        default="smoke",
        help="Test mode to execute (default: smoke)",
    )
    parser.add_argument(
        "--count",
        type=int,
        default=50,
        help="Number of SOS requests to send in stress mode (default: 50)",
    )
    parser.add_argument(
        "--concurrency",
        type=int,
        default=4,
        help="Worker threads in stress mode (default: 4)",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=10.0,
        help="Per-request HTTP timeout in seconds (default: 10.0)",
    )
    parser.add_argument(
        "--save-state",
        dest="save_state",
        help="Recovery mode: write pre-reboot incident IDs and boot_count to JSON file",
    )
    parser.add_argument(
        "--verify-state",
        dest="verify_state",
        help="Recovery mode: verify saved incidents and incremented boot_count after reboot",
    )
    return parser.parse_args(argv)


def main(argv=None):
    args = parse_args(argv)
    try:
        if args.mode == "smoke":
            return run_smoke(args.base_url, args.timeout)
        if args.mode == "stress":
            return run_stress(args.base_url, args.count, args.concurrency, args.timeout)
        if args.mode == "recovery":
            return run_recovery(args.base_url, args.save_state, args.verify_state, args.timeout)
        return 2
    except (AssertionError, RequestFailure, ValueError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
