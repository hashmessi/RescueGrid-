#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct IncidentLocation {
    std::string area;
    std::string landmark;
};

struct Incident {
    std::string id;
    std::string client_token;
    std::string reporter_name;
    IncidentLocation location;
    std::string category;
    uint16_t people_affected = 1;
    std::vector<std::string> vulnerability;
    bool immediate_danger = false;
    std::string description;
    std::string severity = "P2";
    std::vector<std::string> priority_reasons;
    std::string confidence = "UNVERIFIED";
    std::string status = "RECEIVED";
    std::string assigned_team;
    std::string parent_id;
    std::string possible_duplicate_of;
    std::vector<std::string> related_ids;
    std::string resolution_notes;
    uint32_t boot_epoch = 0;
    uint32_t created_at_ms = 0;
    uint32_t updated_at_ms = 0;
};

struct IncidentInput {
    std::string client_token;
    std::string reporter_name;
    std::string area;
    std::string landmark;
    std::string category;
    uint16_t people_affected = 1;
    std::vector<std::string> vulnerability;
    bool immediate_danger = false;
    std::string description;
};
