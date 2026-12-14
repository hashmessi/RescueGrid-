#include "incident_manager.h"

#include <Arduino.h>
#include <algorithm>
#include <cctype>
#include "../config.h"
#include "duplicate_detector.h"
#include "priority_engine.h"

namespace {

int severityRank(const std::string& severity) {
    if (severity == "P0") return 0;
    if (severity == "P1") return 1;
    if (severity == "P2") return 2;
    return 3;
}

std::string toUpperTrimmed(const std::string& raw) {
    size_t start = 0;
    while (start < raw.size() && std::isspace(static_cast<unsigned char>(raw[start]))) {
        ++start;
    }
    size_t end = raw.size();
    while (end > start && std::isspace(static_cast<unsigned char>(raw[end - 1]))) {
        --end;
    }
    std::string out;
    out.reserve(end - start);
    for (size_t i = start; i < end; ++i) {
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(raw[i]))));
    }
    return out;
}

bool isValidLifecycleTransition(const std::string& current, const std::string& next) {
    if (current == "RECEIVED" && next == "REVIEWED") return true;
    if (current == "REVIEWED" && next == "ASSIGNED") return true;
    if (current == "ASSIGNED" && next == "IN_PROGRESS") return true;
    if (current == "IN_PROGRESS" && next == "RESOLVED") return true;
    return false;
}

void appendUniqueString(std::vector<std::string>& vec, const std::string& value) {
    if (value.empty()) {
        return;
    }
    if (std::find(vec.begin(), vec.end(), value) == vec.end()) {
        vec.push_back(value);
    }
}

}  // namespace

IncidentManager::IncidentManager(PersistenceManager& persistence, AuditLogManager& auditLog)
    : persistence_(persistence), auditLog_(auditLog) {}

IncidentManager::~IncidentManager() {
    if (mutex_ != nullptr) {
        vSemaphoreDelete(mutex_);
        mutex_ = nullptr;
    }
}

void IncidentManager::initRespondersLocked() {
    responders_.clear();
    responders_.push_back({"Team Alpha", "Search & Rescue", true, ""});
    responders_.push_back({"Team Bravo", "Swift Evacuation", true, ""});
    responders_.push_back({"Medical Unit 1", "Trauma & Triage", true, ""});
}

void IncidentManager::reconcileRespondersLocked() {
    for (auto& r : responders_) {
        r.available = true;
        r.assigned_incident_id.clear();
    }
    for (const auto& inc : incidents_) {
        if (inc.status == "RESOLVED" || !inc.parent_id.empty() || inc.assigned_team.empty()) {
            continue;
        }
        for (auto& r : responders_) {
            if (r.name == inc.assigned_team) {
                r.available = false;
                r.assigned_incident_id = inc.id;
            }
        }
    }
}

bool IncidentManager::isKnownResponderLocked(const std::string& teamName) const {
    for (const auto& r : responders_) {
        if (r.name == teamName) {
            return true;
        }
    }
    return false;
}

Incident* IncidentManager::findIncidentByIdLocked(const std::string& id) {
    for (auto& inc : incidents_) {
        if (inc.id == id) {
            return &inc;
        }
    }
    return nullptr;
}

const Incident* IncidentManager::findIncidentByIdLocked(const std::string& id) const {
    for (const auto& inc : incidents_) {
        if (inc.id == id) {
            return &inc;
        }
    }
    return nullptr;
}

bool IncidentManager::begin() {
    if (mutex_ == nullptr) {
        mutex_ = xSemaphoreCreateMutex();
        if (mutex_ == nullptr) {
            Serial.println("[INCIDENTS] Failed to create mutex");
            return false;
        }
    }

    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        return false;
    }

    initRespondersLocked();
    const bool loaded = persistence_.loadIncidents(incidents_);
    reconcileRespondersLocked();

    xSemaphoreGive(mutex_);
    return loaded;
}

IncidentOpResult IncidentManager::createOrGetIdempotent(const IncidentInput& input) {
    IncidentOpResult result;

    if (mutex_ == nullptr || xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        result.status = IncidentOpStatus::ERR_BUSY;
        result.message = "Incident store busy";
        return result;
    }

    if (!input.client_token.empty()) {
        for (const auto& existing : incidents_) {
            if (existing.client_token == input.client_token) {
                result.status = IncidentOpStatus::OK_DUPLICATE_TOKEN;
                result.incident = existing;
                xSemaphoreGive(mutex_);
                return result;
            }
        }
    }

    if (incidents_.size() >= RescueGridConfig::MAX_INCIDENTS) {
        result.status = IncidentOpStatus::ERR_CAPACITY_FULL;
        result.message = "Incident capacity full (MAX_INCIDENTS=60)";
        xSemaphoreGive(mutex_);
        return result;
    }

    Incident created;
    created.id = persistence_.allocateIncidentId();
    created.client_token = input.client_token;
    created.reporter_name = input.reporter_name;
    created.location.area = input.area;
    created.location.landmark = input.landmark;
    created.category = input.category.empty() ? "OTHER" : input.category;
    created.people_affected = input.people_affected == 0 ? 1 : input.people_affected;
    created.vulnerability = input.vulnerability;
    created.immediate_danger = input.immediate_danger;
    created.description = input.description;
    created.confidence = "UNVERIFIED";
    created.status = "RECEIVED";
    created.boot_epoch = persistence_.getBootCount();
    created.created_at_ms = millis();
    created.updated_at_ms = created.created_at_ms;

    const PriorityEngine::PriorityResult prio = PriorityEngine::evaluatePriority(created);
    created.severity = prio.severity;
    created.priority_reasons = prio.reasons;

    const DuplicateDetector::DuplicateCheckResult dup =
        DuplicateDetector::detectDuplicate(created, incidents_);
    created.possible_duplicate_of = dup.possible_duplicate_of;
    created.related_ids = dup.related_ids;

    // Preserve previous related_ids on existing incidents in case save fails
    std::vector<std::pair<size_t, std::vector<std::string>>> prevRelatedSnapshots;
    for (const auto& relId : created.related_ids) {
        for (size_t idx = 0; idx < incidents_.size(); ++idx) {
            if (incidents_[idx].id == relId) {
                prevRelatedSnapshots.emplace_back(idx, incidents_[idx].related_ids);
                appendUniqueString(incidents_[idx].related_ids, created.id);
            }
        }
    }

    incidents_.push_back(created);
    const bool persisted = prevRelatedSnapshots.empty()
                               ? persistence_.appendIncident(created, incidents_)
                               : persistence_.saveIncidents(incidents_);
    if (!persisted) {
        incidents_.pop_back();
        for (const auto& snap : prevRelatedSnapshots) {
            incidents_[snap.first].related_ids = snap.second;
        }
        result.status = IncidentOpStatus::ERR_STORAGE_FAILED;
        result.message = "Failed to persist incident to LittleFS";
        xSemaphoreGive(mutex_);
        return result;
    }

    std::string auditDetail = created.severity + " " + created.category + " at " + created.location.area;
    if (!created.possible_duplicate_of.empty()) {
        auditDetail += " (possible duplicate of " + created.possible_duplicate_of + ")";
    }
    auditLog_.recordEvent(created.boot_epoch, "CREATED", created.id, "victim_portal", auditDetail);

    result.status = IncidentOpStatus::OK_CREATED;
    result.incident = std::move(created);
    xSemaphoreGive(mutex_);
    return result;
}

IncidentOpResult IncidentManager::transitionStatus(
    const std::string& id,
    const std::string& nextStatusRaw,
    const std::string& resolutionNotes,
    const std::string& optionalConfidenceRaw
) {
    IncidentOpResult result;
    const std::string nextStatus = toUpperTrimmed(nextStatusRaw);
    const std::string optConf = toUpperTrimmed(optionalConfidenceRaw);

    if (nextStatus != "RECEIVED" && nextStatus != "REVIEWED" &&
        nextStatus != "ASSIGNED" && nextStatus != "IN_PROGRESS" &&
        nextStatus != "RESOLVED") {
        result.status = IncidentOpStatus::ERR_INVALID_INPUT;
        result.message = "status must be RECEIVED, REVIEWED, ASSIGNED, IN_PROGRESS, or RESOLVED";
        return result;
    }

    if (!optConf.empty() && optConf != "UNVERIFIED" && optConf != "VERIFIED") {
        result.status = IncidentOpStatus::ERR_INVALID_INPUT;
        result.message = "confidence must be UNVERIFIED or VERIFIED";
        return result;
    }

    if (mutex_ == nullptr || xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        result.status = IncidentOpStatus::ERR_BUSY;
        result.message = "Incident store busy";
        return result;
    }

    Incident* target = findIncidentByIdLocked(id);
    if (!target) {
        result.status = IncidentOpStatus::ERR_NOT_FOUND;
        result.message = "Incident not found";
        xSemaphoreGive(mutex_);
        return result;
    }

    if (!isValidLifecycleTransition(target->status, nextStatus)) {
        result.status = IncidentOpStatus::ERR_INVALID_TRANSITION;
        result.message = "Invalid lifecycle transition from " + target->status + " to " + nextStatus;
        xSemaphoreGive(mutex_);
        return result;
    }

    if (nextStatus == "ASSIGNED" && target->assigned_team.empty()) {
        result.status = IncidentOpStatus::ERR_INVALID_TRANSITION;
        result.message = "Cannot transition to ASSIGNED without assigned_team; use /assign";
        xSemaphoreGive(mutex_);
        return result;
    }

    const Incident snapshot = *target;
    const std::string prevStatus = target->status;

    target->status = nextStatus;
    if (!resolutionNotes.empty()) {
        target->resolution_notes = resolutionNotes;
    }
    if (!optConf.empty()) {
        target->confidence = optConf;
    }
    target->updated_at_ms = millis();

    if (!persistence_.saveIncidents(incidents_)) {
        *target = snapshot;
        result.status = IncidentOpStatus::ERR_STORAGE_FAILED;
        result.message = "Failed to persist status update";
        xSemaphoreGive(mutex_);
        return result;
    }

    reconcileRespondersLocked();
    auditLog_.recordEvent(
        persistence_.getBootCount(),
        "STATUS_CHANGE",
        target->id,
        "coordinator",
        prevStatus + " -> " + nextStatus
    );

    result.status = IncidentOpStatus::OK_UPDATED;
    result.incident = *target;
    xSemaphoreGive(mutex_);
    return result;
}

IncidentOpResult IncidentManager::verifyIncident(const std::string& id) {
    IncidentOpResult result;

    if (mutex_ == nullptr || xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        result.status = IncidentOpStatus::ERR_BUSY;
        result.message = "Incident store busy";
        return result;
    }

    Incident* target = findIncidentByIdLocked(id);
    if (!target) {
        result.status = IncidentOpStatus::ERR_NOT_FOUND;
        result.message = "Incident not found";
        xSemaphoreGive(mutex_);
        return result;
    }

    const Incident snapshot = *target;
    target->confidence = "VERIFIED";
    target->updated_at_ms = millis();

    if (!persistence_.saveIncidents(incidents_)) {
        *target = snapshot;
        result.status = IncidentOpStatus::ERR_STORAGE_FAILED;
        result.message = "Failed to persist verification";
        xSemaphoreGive(mutex_);
        return result;
    }

    auditLog_.recordEvent(
        persistence_.getBootCount(),
        "VERIFIED",
        target->id,
        "coordinator",
        "Confidence marked VERIFIED"
    );

    result.status = IncidentOpStatus::OK_UPDATED;
    result.incident = *target;
    xSemaphoreGive(mutex_);
    return result;
}

IncidentOpResult IncidentManager::assignResponder(const std::string& id, const std::string& teamName) {
    IncidentOpResult result;

    if (teamName.empty()) {
        result.status = IncidentOpStatus::ERR_INVALID_INPUT;
        result.message = "assigned_team is required";
        return result;
    }

    if (mutex_ == nullptr || xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        result.status = IncidentOpStatus::ERR_BUSY;
        result.message = "Incident store busy";
        return result;
    }

    if (!isKnownResponderLocked(teamName)) {
        result.status = IncidentOpStatus::ERR_INVALID_INPUT;
        result.message = "Unknown responder team (valid: Team Alpha, Team Bravo, Medical Unit 1)";
        xSemaphoreGive(mutex_);
        return result;
    }

    Incident* target = findIncidentByIdLocked(id);
    if (!target) {
        result.status = IncidentOpStatus::ERR_NOT_FOUND;
        result.message = "Incident not found";
        xSemaphoreGive(mutex_);
        return result;
    }

    if (target->status == "RESOLVED") {
        result.status = IncidentOpStatus::ERR_INVALID_TRANSITION;
        result.message = "Cannot assign responder to a RESOLVED incident";
        xSemaphoreGive(mutex_);
        return result;
    }

    for (const auto& r : responders_) {
        if (r.name == teamName && !r.available && r.assigned_incident_id != id) {
            result.status = IncidentOpStatus::ERR_INVALID_TRANSITION;
            result.message = "Responder already deployed on " + r.assigned_incident_id;
            xSemaphoreGive(mutex_);
            return result;
        }
    }

    const Incident snapshot = *target;
    target->assigned_team = teamName;
    if (target->status == "RECEIVED" || target->status == "REVIEWED") {
        target->status = "ASSIGNED";
    }
    target->updated_at_ms = millis();

    if (!persistence_.saveIncidents(incidents_)) {
        *target = snapshot;
        result.status = IncidentOpStatus::ERR_STORAGE_FAILED;
        result.message = "Failed to persist responder assignment";
        xSemaphoreGive(mutex_);
        return result;
    }

    reconcileRespondersLocked();
    auditLog_.recordEvent(
        persistence_.getBootCount(),
        "ASSIGNED",
        target->id,
        "coordinator",
        "Assigned " + teamName
    );

    result.status = IncidentOpStatus::OK_UPDATED;
    result.incident = *target;
    xSemaphoreGive(mutex_);
    return result;
}

IncidentOpResult IncidentManager::mergeIncident(const std::string& childId, const std::string& parentId) {
    IncidentOpResult result;

    if (parentId.empty()) {
        result.status = IncidentOpStatus::ERR_INVALID_INPUT;
        result.message = "parent_id is required";
        return result;
    }
    if (childId == parentId) {
        result.status = IncidentOpStatus::ERR_INVALID_INPUT;
        result.message = "Cannot merge an incident into itself";
        return result;
    }

    if (mutex_ == nullptr || xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        result.status = IncidentOpStatus::ERR_BUSY;
        result.message = "Incident store busy";
        return result;
    }

    Incident* child = findIncidentByIdLocked(childId);
    Incident* parent = findIncidentByIdLocked(parentId);
    if (!child || !parent) {
        result.status = IncidentOpStatus::ERR_NOT_FOUND;
        result.message = !child ? "Child incident not found" : "Parent incident not found";
        xSemaphoreGive(mutex_);
        return result;
    }

    if (!parent->parent_id.empty()) {
        result.status = IncidentOpStatus::ERR_INVALID_TRANSITION;
        result.message = "Target parent is itself merged under " + parent->parent_id;
        xSemaphoreGive(mutex_);
        return result;
    }

    if (child->status == "RESOLVED") {
        result.status = IncidentOpStatus::ERR_INVALID_TRANSITION;
        result.message = "Cannot merge a RESOLVED incident";
        xSemaphoreGive(mutex_);
        return result;
    }

    for (const auto& inc : incidents_) {
        if (inc.parent_id == childId) {
            result.status = IncidentOpStatus::ERR_INVALID_TRANSITION;
            result.message = "Cannot merge an incident that already has linked child reports";
            xSemaphoreGive(mutex_);
            return result;
        }
    }

    const Incident snapshot = *child;
    child->parent_id = parentId;
    child->possible_duplicate_of = parentId;
    child->assigned_team.clear();
    child->updated_at_ms = millis();

    if (!persistence_.saveIncidents(incidents_)) {
        *child = snapshot;
        result.status = IncidentOpStatus::ERR_STORAGE_FAILED;
        result.message = "Failed to persist merge link";
        xSemaphoreGive(mutex_);
        return result;
    }

    reconcileRespondersLocked();

    auditLog_.recordEvent(
        persistence_.getBootCount(),
        "MERGED",
        child->id,
        "coordinator",
        "Linked non-destructively to parent " + parentId
    );

    result.status = IncidentOpStatus::OK_UPDATED;
    result.incident = *child;
    xSemaphoreGive(mutex_);
    return result;
}

bool IncidentManager::getIncidentDetail(const std::string& id, IncidentDetail& outDetail) const {
    if (mutex_ == nullptr || xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        return false;
    }

    const Incident* target = findIncidentByIdLocked(id);
    if (!target) {
        xSemaphoreGive(mutex_);
        return false;
    }

    outDetail.incident = *target;
    outDetail.linked_reports.clear();
    outDetail.related_reports.clear();

    for (const auto& inc : incidents_) {
        if (inc.id == target->id) {
            continue;
        }
        if (inc.parent_id == target->id) {
            outDetail.linked_reports.push_back(inc);
        }
        if (std::find(target->related_ids.begin(), target->related_ids.end(), inc.id) !=
            target->related_ids.end()) {
            outDetail.related_reports.push_back(inc);
        }
    }

    xSemaphoreGive(mutex_);
    return true;
}

std::vector<Incident> IncidentManager::getAllIncidentsSorted() const {
    std::vector<Incident> copy;
    if (mutex_ != nullptr && xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) == pdTRUE) {
        copy = incidents_;
        xSemaphoreGive(mutex_);
    }

    std::sort(copy.begin(), copy.end(), [](const Incident& a, const Incident& b) {
        const int rankA = severityRank(a.severity);
        const int rankB = severityRank(b.severity);
        if (rankA != rankB) {
            return rankA < rankB;
        }
        if (a.boot_epoch != b.boot_epoch) {
            return a.boot_epoch < b.boot_epoch;
        }
        if (a.created_at_ms != b.created_at_ms) {
            return a.created_at_ms < b.created_at_ms;
        }
        return a.id < b.id;
    });

    return copy;
}

std::vector<ResponderInfo> IncidentManager::getResponders() const {
    std::vector<ResponderInfo> copy;
    if (mutex_ != nullptr && xSemaphoreTake(mutex_, pdMS_TO_TICKS(1000)) == pdTRUE) {
        copy = responders_;
        xSemaphoreGive(mutex_);
    }
    return copy;
}

size_t IncidentManager::getIncidentCount() const {
    size_t count = 0;
    if (mutex_ != nullptr && xSemaphoreTake(mutex_, pdMS_TO_TICKS(1000)) == pdTRUE) {
        count = incidents_.size();
        xSemaphoreGive(mutex_);
    }
    return count;
}
