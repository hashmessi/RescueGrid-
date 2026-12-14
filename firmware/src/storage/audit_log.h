#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

struct AuditEntry {
    uint32_t ts_ms = 0;
    uint32_t boot_epoch = 0;
    std::string action;
    std::string incident_id;
    std::string actor;
    std::string details;
};

class AuditLogManager {
public:
    AuditLogManager() = default;
    ~AuditLogManager();

    bool begin();
    bool recordEvent(
        uint32_t bootEpoch,
        const std::string& action,
        const std::string& incidentId,
        const std::string& actor,
        const std::string& details
    );
    std::vector<AuditEntry> getRecentEntries(size_t limit = 50) const;
    size_t getEntryCount() const;

private:
    bool loadFromPath(const char* path);
    bool appendEntryToFile(const AuditEntry& entry) const;
    bool compactFile() const;

    std::deque<AuditEntry> entries_;
    mutable SemaphoreHandle_t mutex_ = nullptr;
    bool initialized_ = false;
};
