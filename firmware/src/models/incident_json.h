#pragma once

#include <ArduinoJson.h>
#include "incident.h"

namespace IncidentJson {

inline void writeOptionalString(JsonObject obj, const char* key, const std::string& val) {
    if (val.empty()) {
        obj[key] = nullptr;
    } else {
        obj[key] = val.c_str();
    }
}

inline void toJson(const Incident& inc, JsonObject obj) {
    obj["id"] = inc.id.c_str();
    obj["client_token"] = inc.client_token.c_str();
    obj["reporter_name"] = inc.reporter_name.c_str();

    JsonObject loc = obj["location"].to<JsonObject>();
    loc["area"] = inc.location.area.c_str();
    loc["landmark"] = inc.location.landmark.c_str();

    obj["category"] = inc.category.c_str();
    obj["people_affected"] = inc.people_affected;

    JsonArray vuln = obj["vulnerability"].to<JsonArray>();
    for (const auto& v : inc.vulnerability) {
        vuln.add(v.c_str());
    }

    obj["immediate_danger"] = inc.immediate_danger;
    obj["description"] = inc.description.c_str();
    obj["severity"] = inc.severity.c_str();

    JsonArray reasons = obj["priority_reasons"].to<JsonArray>();
    for (const auto& r : inc.priority_reasons) {
        reasons.add(r.c_str());
    }

    obj["confidence"] = inc.confidence.c_str();
    obj["status"] = inc.status.c_str();
    writeOptionalString(obj, "assigned_team", inc.assigned_team);
    writeOptionalString(obj, "parent_id", inc.parent_id);
    writeOptionalString(obj, "possible_duplicate_of", inc.possible_duplicate_of);

    JsonArray related = obj["related_ids"].to<JsonArray>();
    for (const auto& rel : inc.related_ids) {
        related.add(rel.c_str());
    }

    obj["resolution_notes"] = inc.resolution_notes.c_str();
    obj["boot_epoch"] = inc.boot_epoch;
    obj["created_at_ms"] = inc.created_at_ms;
    obj["updated_at_ms"] = inc.updated_at_ms;
}

inline bool fromJson(JsonObjectConst item, Incident& inc) {
    inc = Incident{};
    inc.id = item["id"] | "";
    if (inc.id.empty()) {
        return false;
    }

    inc.client_token = item["client_token"] | "";
    inc.reporter_name = item["reporter_name"] | "";

    if (item["location"].is<JsonObjectConst>()) {
        JsonObjectConst loc = item["location"].as<JsonObjectConst>();
        inc.location.area = loc["area"] | "";
        inc.location.landmark = loc["landmark"] | "";
    }

    inc.category = item["category"] | "OTHER";
    inc.people_affected = item["people_affected"] | static_cast<uint16_t>(1);

    if (item["vulnerability"].is<JsonArrayConst>()) {
        for (JsonVariantConst v : item["vulnerability"].as<JsonArrayConst>()) {
            const char* s = v.as<const char*>();
            if (s && s[0] != '\0') {
                inc.vulnerability.emplace_back(s);
            }
        }
    }

    inc.immediate_danger = item["immediate_danger"] | false;
    inc.description = item["description"] | "";
    inc.severity = item["severity"] | "P2";

    if (item["priority_reasons"].is<JsonArrayConst>()) {
        for (JsonVariantConst r : item["priority_reasons"].as<JsonArrayConst>()) {
            const char* s = r.as<const char*>();
            if (s && s[0] != '\0') {
                inc.priority_reasons.emplace_back(s);
            }
        }
    }

    inc.confidence = item["confidence"] | "UNVERIFIED";
    inc.status = item["status"] | "RECEIVED";
    inc.assigned_team = item["assigned_team"] | "";
    inc.parent_id = item["parent_id"] | "";
    inc.possible_duplicate_of = item["possible_duplicate_of"] | "";
    if (item["related_ids"].is<JsonArrayConst>()) {
        for (JsonVariantConst r : item["related_ids"].as<JsonArrayConst>()) {
            const char* s = r.as<const char*>();
            if (s && s[0] != '\0') {
                inc.related_ids.emplace_back(s);
            }
        }
    }
    inc.resolution_notes = item["resolution_notes"] | "";
    inc.boot_epoch = item["boot_epoch"] | static_cast<uint32_t>(0);
    inc.created_at_ms = item["created_at_ms"] | static_cast<uint32_t>(0);
    inc.updated_at_ms = item["updated_at_ms"] | static_cast<uint32_t>(0);
    return true;
}

}  // namespace IncidentJson
