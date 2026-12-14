#pragma once

#include <ESPAsyncWebServer.h>
#include <string>
#include "../incidents/incident_manager.h"
#include "../storage/audit_log.h"
#include "../storage/persistence.h"
#include "wifi_ap.h"

class HttpServerManager {
public:
    HttpServerManager(
        WifiApManager& wifiAp,
        PersistenceManager& persistence,
        IncidentManager& incidentManager,
        AuditLogManager& auditLog
    );

    void begin();

private:
    void registerCaptivePortalRoutes();
    void registerApiRoutes();
    void handleCreateIncident(AsyncWebServerRequest* request);
    void handleListIncidents(AsyncWebServerRequest* request);
    void handleIncidentSubroute(AsyncWebServerRequest* request);
    void handleGetIncidentDetail(AsyncWebServerRequest* request, const std::string& id);
    void handlePatchStatus(AsyncWebServerRequest* request, const std::string& id);
    void handleAssignResponder(AsyncWebServerRequest* request, const std::string& id);
    void handleMergeIncident(AsyncWebServerRequest* request, const std::string& id);
    void handleVerifyIncident(AsyncWebServerRequest* request, const std::string& id);
    void handleListResponders(AsyncWebServerRequest* request);
    void handleListAudit(AsyncWebServerRequest* request);
    void handleSystemStatus(AsyncWebServerRequest* request);

    WifiApManager& wifiAp_;
    PersistenceManager& persistence_;
    IncidentManager& incidentManager_;
    AuditLogManager& auditLog_;
    AsyncWebServer server_;
};
