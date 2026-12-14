#pragma once

#include <Preferences.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "../models/incident.h"

class PersistenceManager {
public:
    bool begin();
    std::string allocateIncidentId();
    bool loadIncidents(std::vector<Incident>& out);
    bool appendIncident(const Incident& incident, const std::vector<Incident>& allIncidents);
    bool saveIncidents(const std::vector<Incident>& incidents);

    uint32_t getBootCount() const { return bootCount_; }
    uint32_t getNextIdNumber() const { return nextId_; }
    const std::string& getCoordinatorPin() const { return coordinatorPin_; }
    bool verifyCoordinatorPin(const std::string& pin) const { return pin == coordinatorPin_; }
    size_t getLittleFsUsedBytes() const;
    size_t getLittleFsTotalBytes() const;

private:
    void syncNextIdWithIncidents(const std::vector<Incident>& incidents);
    bool loadFromPath(const char* path, std::vector<Incident>& out) const;
    bool replayWalFromPath(const char* path, std::vector<Incident>& out) const;

    Preferences prefs_;
    uint32_t bootCount_ = 0;
    uint32_t nextId_ = 1;
    size_t walCount_ = 0;
    std::string coordinatorPin_;
    bool initialized_ = false;
};
