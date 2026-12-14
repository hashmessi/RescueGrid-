#pragma once

#include <cstdint>

namespace RescueGridConfig {
    // SoftAP Wi-Fi configuration
    constexpr const char* AP_SSID = "RESCUEGRID-SOS";
    constexpr const char* AP_PASS = "rescue2026";
    constexpr uint8_t AP_CHANNEL = 1;
    constexpr uint8_t AP_MAX_CONNECTIONS = 8;

    // Network IP configuration (192.168.4.1)
    constexpr uint8_t AP_IP_OCTETS[4] = {192, 168, 4, 1};
    constexpr uint8_t AP_SUBNET_OCTETS[4] = {255, 255, 255, 0};
    constexpr uint16_t DNS_PORT = 53;
    constexpr uint16_t HTTP_PORT = 80;

    // Storage & Memory bounds
    constexpr const char* NVS_NAMESPACE = "rescuegrid";
    constexpr const char* DEFAULT_COORDINATOR_PIN = "2026";
    constexpr const char* INCIDENTS_FILE = "/incidents.json";
    constexpr const char* INCIDENTS_TMP_FILE = "/incidents.tmp";
    constexpr const char* INCIDENTS_WAL_FILE = "/incidents.wal";
    constexpr const char* AUDIT_FILE = "/audit.jsonl";
    constexpr const char* AUDIT_TMP_FILE = "/audit.tmp";
    constexpr std::size_t MAX_INCIDENTS = 60;
    constexpr std::size_t MAX_WAL_ENTRIES_BEFORE_COMPACT = 20;
    constexpr std::size_t MAX_AUDIT_ENTRIES = 100;
    constexpr std::size_t MAX_HTTP_BODY_BYTES = 4096;

    // ---- Piezo discs (bare 2-wire, jumper wires only) ----
    // Only ADC1 pins are readable while the SoftAP radio is running, and only
    // GPIO32/33 are ADC1 *and* PWM capable *and* carry an internal pull-down
    // (the DC bleed path a bare disc needs). Two discs therefore split cleanly:
    // one screams, one listens.
    constexpr uint8_t PIEZO_BUZZER_PIN = 32;
    constexpr uint8_t PIEZO_SENSOR_PIN = 33;

    // The detuned discs ring for tens of ms after a strike, so a 60 ms mask
    // window plus 3 distinct strikes is what separates a knock cadence from
    // ambient bumps and handling noise.
    constexpr uint16_t PIEZO_SAMPLE_INTERVAL_MS = 2;
    constexpr int16_t PIEZO_KNOCK_THRESHOLD = 900;
    constexpr int16_t PIEZO_NOISE_FLOOR = 250;
    constexpr uint32_t PIEZO_MASK_WINDOW_MS = 60;
    constexpr uint32_t PIEZO_BURST_WINDOW_MS = 2000;
    constexpr uint8_t PIEZO_KNOCKS_REQUIRED = 3;

    // Guards MAX_INCIDENTS: one sensor incident per minute at most.
    constexpr uint32_t PIEZO_INCIDENT_COOLDOWN_MS = 60000;
    // How often the buzzer re-reads incident state (vector copy, keep it cheap).
    constexpr uint32_t ALERT_REFRESH_INTERVAL_MS = 500;
}
