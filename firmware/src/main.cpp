#include <Arduino.h>

#include <string>
#include <vector>

#include "alerts/alert_buzzer.h"
#include "config.h"
#include "incidents/incident_manager.h"
#include "incidents/piezo_detector.h"
#include "network/http_server.h"
#include "network/wifi_ap.h"
#include "storage/audit_log.h"
#include "storage/persistence.h"

namespace {

PersistenceManager persistence;
AuditLogManager auditLog;
IncidentManager incidentManager(persistence, auditLog);
WifiApManager wifiAp;
HttpServerManager httpServer(wifiAp, persistence, incidentManager, auditLog);

rescuegrid::PiezoDetector::Config buildPiezoConfig() {
    rescuegrid::PiezoDetector::Config cfg;
    cfg.knock_threshold = RescueGridConfig::PIEZO_KNOCK_THRESHOLD;
    cfg.mask_window_ms = RescueGridConfig::PIEZO_MASK_WINDOW_MS;
    cfg.burst_window_ms = RescueGridConfig::PIEZO_BURST_WINDOW_MS;
    cfg.knocks_required = RescueGridConfig::PIEZO_KNOCKS_REQUIRED;
    cfg.cooldown_ms = RescueGridConfig::PIEZO_INCIDENT_COOLDOWN_MS;
    return cfg;
}

rescuegrid::PiezoDetector piezoDetector(buildPiezoConfig());
rescuegrid::AlertBuzzer alertBuzzer;

uint32_t lastPiezoSampleMs = 0;
uint32_t lastAlertRefreshMs = 0;
rescuegrid::AlertLevel cachedAlertLevel = rescuegrid::AlertLevel::NONE;

/**
 * Highest severity still sitting in RECEIVED, re-read on an interval because
 * getAllIncidentsSorted() copies the whole store under the manager's mutex.
 */
rescuegrid::AlertLevel computeAlertLevel() {
    const std::vector<Incident> incidents = incidentManager.getAllIncidentsSorted();
    bool has_p1 = false;
    for (const auto& incident : incidents) {
        if (incident.status != "RECEIVED") {
            continue;  // a coordinator already touched it: treated as acknowledged
        }
        if (incident.severity == "P0") {
            return rescuegrid::AlertLevel::CRITICAL;
        }
        if (incident.severity == "P1") {
            has_p1 = true;
        }
    }
    return has_p1 ? rescuegrid::AlertLevel::ATTENTION : rescuegrid::AlertLevel::NONE;
}

/**
 * A recognised knock cadence means somebody is signalling from the node's own
 * position, so it enters the store as a P0 with UNVERIFIED confidence. The
 * token is bucketed by boot count + 30 s so a burst cannot duplicate itself on
 * storage retries.
 */
void createSensorIncident(uint8_t knocks, uint32_t now_ms) {
    IncidentInput input;
    input.client_token = "PIEZO-" + std::to_string(persistence.getBootCount()) + "-" +
                         std::to_string(now_ms / 30000u);
    input.reporter_name = "RESCUEGRID sensor node";
    input.area = "Unmapped (sensor node)";
    input.landmark = "Piezo disc on the node enclosure";
    input.category = "TRAPPED";
    input.people_affected = 1;
    input.immediate_danger = true;
    input.description = "Piezo knock sensor detected " + std::to_string(knocks) +
                        " distinct strikes within " +
                        std::to_string(RescueGridConfig::PIEZO_BURST_WINDOW_MS) +
                        " ms. Possible trapped survivor signalling at the node. "
                        "Not yet confirmed by a human.";

    const IncidentOpResult result = incidentManager.createOrGetIdempotent(input);
    switch (result.status) {
        case IncidentOpStatus::OK_CREATED:
            Serial.printf("[RESCUEGRID] Piezo cadence -> %s (%s)\n", result.incident.id.c_str(),
                          result.incident.severity.c_str());
            break;
        case IncidentOpStatus::OK_DUPLICATE_TOKEN:
            Serial.println("[RESCUEGRID] Piezo cadence already recorded for this window");
            break;
        case IncidentOpStatus::ERR_CAPACITY_FULL:
            Serial.println("[RESCUEGRID] Piezo cadence dropped: incident store full");
            break;
        default:
            Serial.printf("[RESCUEGRID] Piezo cadence rejected: %s\n", result.message.c_str());
            break;
    }
}

void initPiezoHardware() {
    analogSetPinAttenuation(RescueGridConfig::PIEZO_SENSOR_PIN, ADC_11db);

    if (!alertBuzzer.begin(RescueGridConfig::PIEZO_BUZZER_PIN)) {
        Serial.println("[RESCUEGRID] WARN: piezo buzzer LEDC attach failed");
    }

    // One-shot baseline read so a miswired or shorted disc is obvious in the
    // serial log instead of silently never triggering.
    int16_t baseline_peak = 0;
    for (uint8_t i = 0; i < 16; ++i) {
        const int sample = analogRead(RescueGridConfig::PIEZO_SENSOR_PIN);
        if (sample > baseline_peak) {
            baseline_peak = static_cast<int16_t>(sample);
        }
        delay(2);
    }
    Serial.printf("[RESCUEGRID] Piezo listen pin=%u bumper=%u baseline_peak=%d threshold=%d\n",
                  RescueGridConfig::PIEZO_SENSOR_PIN, RescueGridConfig::PIEZO_BUZZER_PIN,
                  baseline_peak, RescueGridConfig::PIEZO_KNOCK_THRESHOLD);
    if (baseline_peak > RescueGridConfig::PIEZO_NOISE_FLOOR) {
        Serial.println("[RESCUEGRID] WARN: resting level above noise floor - disc pressed or leads shorted?");
    }
}

void servicePiezo(uint32_t now_ms) {
    if (now_ms - lastAlertRefreshMs >= RescueGridConfig::ALERT_REFRESH_INTERVAL_MS) {
        lastAlertRefreshMs = now_ms;
        cachedAlertLevel = computeAlertLevel();
    }

    const bool sounding = alertBuzzer.update(cachedAlertLevel, now_ms);

    // The node's own siren couples straight into the listening disc, so the
    // input is muted while a tone is playing and only trusted once the disc
    // has had time to stop ringing.
    const bool listening =
        !sounding && alertBuzzer.silenceElapsedMs(now_ms) >= RescueGridConfig::PIEZO_MASK_WINDOW_MS;
    piezoDetector.setMuted(!listening);

    if (!listening) {
        return;
    }
    if (now_ms - lastPiezoSampleMs < RescueGridConfig::PIEZO_SAMPLE_INTERVAL_MS) {
        return;
    }
    lastPiezoSampleMs = now_ms;

    const int16_t sample = static_cast<int16_t>(analogRead(RescueGridConfig::PIEZO_SENSOR_PIN));
    const rescuegrid::PiezoDetector::Result result = piezoDetector.feed(sample, now_ms);
    if (result == rescuegrid::PiezoDetector::Result::TRIGGER) {
        createSensorIncident(piezoDetector.config().knocks_required, now_ms);
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(150);
    Serial.println("\n[RESCUEGRID] Booting offline emergency node...");

    if (!persistence.begin()) {
        Serial.println("[RESCUEGRID] CRITICAL: Persistence init failed");
    }
    if (!auditLog.begin()) {
        Serial.println("[RESCUEGRID] CRITICAL: AuditLog init failed");
    }
    if (!incidentManager.begin()) {
        Serial.println("[RESCUEGRID] CRITICAL: IncidentManager init failed");
    }
    if (!wifiAp.begin()) {
        Serial.println("[RESCUEGRID] CRITICAL: SoftAP init failed");
    }

    httpServer.begin();
    initPiezoHardware();
    Serial.println("[RESCUEGRID] Node ready at http://192.168.4.1/");
}

void loop() {
    wifiAp.processDns();
    servicePiezo(millis());
}
