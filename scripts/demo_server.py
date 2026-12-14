"""Local demo server for RESCUEGRID UI verification.

Serves data/ statically and stubs the ESP32 JSON API with sample incidents,
so the SOS portal and coordinator dashboard can be reviewed without hardware.
This is NOT the device firmware: for the real thing, flash with PlatformIO
(pio run -t upload && pio run -t uploadfs) and connect to RESCUEGRID-SOS Wi-Fi.

Usage: py -3 scripts/demo_server.py [port]   (default 8931)
Stop: Ctrl+C in the terminal running it, or ask the agent to kill it.
"""
import functools
import http.server
import json
import sys
from pathlib import Path

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8931
DATA_DIR = Path(__file__).resolve().parent.parent / "data"

SYSTEM = {"ssid": "RESCUEGRID-SOS", "boot_count": 3, "incident_count": 4, "max_incidents": 60,
          "connected_clients": 2, "littlefs_used": 850 * 1024, "littlefs_total": 1440 * 1024,
          "free_heap": 180 * 1024, "uptime_ms": 3723000}
INC = [
    {"id": "INC-0004", "severity": "P0", "status": "RECEIVED", "category": "TRAPPED", "confidence": "UNVERIFIED",
     "location": {"area": "Block C, 2nd Floor", "landmark": "Near East stairwell"},
     "immediate_danger": True, "people_affected": 4, "vulnerability": ["CHILD"], "assigned_team": "",
     "reporter_name": "", "description": "Terrace slab collapsed, people trapped on first floor.", "resolution_notes": "",
     "boot_epoch": 3, "created_at_ms": 900000, "updated_at_ms": 900000, "parent_id": "", "possible_duplicate_of": "",
     "related_ids": [], "priority_reasons": ["Immediate danger reported", "Child present", "4 people affected"]},
    {"id": "INC-0003", "severity": "P1", "status": "ASSIGNED", "category": "MEDICAL", "confidence": "VERIFIED",
     "location": {"area": "House 12, Canal Road", "landmark": "Near the old bridge"},
     "immediate_danger": False, "people_affected": 1, "vulnerability": ["ELDERLY"], "assigned_team": "Team Bravo",
     "reporter_name": "Meena", "description": "Elderly resident needs insulin, road to clinic blocked.", "resolution_notes": "",
     "boot_epoch": 3, "created_at_ms": 600000, "updated_at_ms": 2400000, "parent_id": "", "possible_duplicate_of": "INC-0004",
     "related_ids": [], "priority_reasons": ["Vulnerable person present"]},
    {"id": "INC-0002", "severity": "P2", "status": "REVIEWED", "category": "FLOODED", "confidence": "VERIFIED",
     "location": {"area": "Block A, Ground Floor", "landmark": "Behind the community hall"},
     "immediate_danger": False, "people_affected": 6, "vulnerability": [], "assigned_team": "",
     "reporter_name": "", "description": "Water up to knee level at ground floor, elderly couple inside.", "resolution_notes": "",
     "boot_epoch": 3, "created_at_ms": 300000, "updated_at_ms": 1800000, "parent_id": "", "possible_duplicate_of": "",
     "related_ids": [], "priority_reasons": ["6 people affected"]},
    {"id": "INC-0001", "severity": "P3", "status": "RESOLVED", "category": "SUPPLIES", "confidence": "VERIFIED",
     "location": {"area": "Block C, Terrace", "landmark": ""},
     "immediate_danger": False, "people_affected": 12, "vulnerability": [], "assigned_team": "Medical Unit 1",
     "reporter_name": "Arun", "description": "Drinking water and dry rations delivered to block C.",
     "resolution_notes": "Delivered by boat team.",
     "boot_epoch": 2, "created_at_ms": 3600000, "updated_at_ms": 100000, "parent_id": "", "possible_duplicate_of": "",
     "related_ids": [], "priority_reasons": []},
]
RESPONDERS = {"responders": [
    {"name": "Team Alpha", "role": "Rescue", "available": True, "assigned_incident_id": ""},
    {"name": "Team Bravo", "role": "Rescue", "available": False, "assigned_incident_id": "INC-0003"},
    {"name": "Medical Unit 1", "role": "Medical", "available": True, "assigned_incident_id": ""}]}
AUDIT = {"entries": [
    {"boot_epoch": 3, "ts_ms": 900000, "action": "CREATED", "incident_id": "INC-0004", "actor": "victim-portal", "details": "SOS submitted from Block C"},
    {"boot_epoch": 3, "ts_ms": 2400000, "action": "ASSIGNED", "incident_id": "INC-0003", "actor": "coordinator", "details": "Assigned to Team Bravo"},
    {"boot_epoch": 3, "ts_ms": 1800000, "action": "VERIFIED", "incident_id": "INC-0002", "actor": "coordinator", "details": "Report verified by phone"}]}


class Handler(http.server.SimpleHTTPRequestHandler):
    def do_GET(self):
        if self.path.startswith("/api/"):
            self.reply_api()
        else:
            if self.path == "/":
                self.path = "/index.html"
            super().do_GET()

    def do_POST(self):
        self.reply_api()

    def reply_api(self):
        path = self.path.split("?")[0]
        if path == "/api/system":
            body = SYSTEM
        elif path == "/api/responders":
            body = RESPONDERS
        elif path == "/api/audit":
            body = AUDIT
        elif path.startswith("/api/incidents/"):
            tail = path.rsplit("/", 1)[-1]
            if self.command == "POST" or tail == "merge":
                body = {"ok": True}
            else:
                inc = next((i for i in INC if i["id"] == tail), INC[0])
                body = {"incident": inc, "linked_reports": [], "related_reports": []}
        elif path == "/api/incidents":
            body = {"incidents": INC} if self.command == "GET" else {"incident": INC[0]}
        else:
            self.send_response(404)
            self.end_headers()
            return
        raw = json.dumps(body).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def log_message(self, fmt, *args):
        sys.stderr.write("%s - %s\n" % (self.address_string(), fmt % args))


if __name__ == "__main__":
    server = http.server.ThreadingHTTPServer(("127.0.0.1", PORT), functools.partial(Handler, directory=str(DATA_DIR)))
    print(f"RESCUEGRID demo (stub API) on http://127.0.0.1:{PORT}/  SOS=http://127.0.0.1:{PORT}/index.html  Dashboard=http://127.0.0.1:{PORT}/dashboard.html", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
