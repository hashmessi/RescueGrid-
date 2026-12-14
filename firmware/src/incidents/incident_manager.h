#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <cstddef>
#include <string>
#include <vector>
#include "../models/incident.h"
#include "../storage/audit_log.h"
#include "../storage/persistence.h"

enum class IncidentOpStatus {
    OK_CREATED,
    OK_DUPLICATE_TOKEN,
    OK_UPDATED,
    ERR_NOT_FOUND,
    ERR_INVALID_INPUT,
    ERR_INVALID_TRANSITION,
    ERR_CAPACITY_FULL,
    ERR_STORAGE_FAILED,
    ERR_BUSY
};

struct IncidentOpResult {
    IncidentOpStatus status = IncidentOpStatus::ERR_STORAGE_FAILED;
    std::string message;
    Incident incident;
};

struct ResponderInfo {
    std::string name;
    std::string role;
    bool available = true;
    std::string assigned_incident_id;
};

struct IncidentDetail {
    Incident incident;
    std::vector<Incident> linked_reports;
    std::vector<Incident> related_reports;
};

class IncidentManager {
public:
    IncidentManager(PersistenceManager& persistence, AuditLogManager& auditLog);
    ~IncidentManager();

    bool begin();

    IncidentOpResult createOrGetIdempotent(const IncidentInput& input);
    IncidentOpResult transitionStatus(
        const std::string& id,
        const std::string& nextStatus,
        const std::string& resolutionNotes,
        const std::string& optionalConfidence
    );
    IncidentOpResult verifyIncident(const std::string& id);
    IncidentOpResult assignResponder(const std::string& id, const std::string& teamName);
    IncidentOpResult mergeIncident(const std::string& childId, const std::string& parentId);

    bool getIncidentDetail(const std::string& id, IncidentDetail& outDetail) const;
    std::vector<Incident> getAllIncidentsSorted() const;
    std::vector<ResponderInfo> getResponders() const;
    size_t getIncidentCount() const;

private:
    Incident* findIncidentByIdLocked(const std::string& id);
    const Incident* findIncidentByIdLocked(const std::string& id) const;
    void initRespondersLocked();
    void reconcileRespondersLocked();
    bool isKnownResponderLocked(const std::string& teamName) const;

    PersistenceManager& persistence_;
    AuditLogManager& auditLog_;
    std::vector<Incident> incidents_;
    std::vector<ResponderInfo> responders_;
    mutable SemaphoreHandle_t mutex_ = nullptr;
};
