#include "http_server.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include "../config.h"
#include "../models/incident_json.h"

namespace {

struct RawRequestBody {
    size_t len;
    bool overflow;
    char buf[RescueGridConfig::MAX_HTTP_BODY_BYTES + 1];
};

std::string trimBounded(const char* raw, size_t maxLen) {
    if (!raw) {
        return "";
    }
    const char* start = raw;
    while (*start && std::isspace(static_cast<unsigned char>(*start))) {
        ++start;
    }
    const char* end = start + std::strlen(start);
    while (end > start && std::isspace(static_cast<unsigned char>(*(end - 1)))) {
        --end;
    }
    size_t outLen = static_cast<size_t>(end - start);
    if (outLen > maxLen) {
        outLen = maxLen;
    }
    return std::string(start, outLen);
}

bool isValidCategory(const std::string& cat) {
    return cat == "TRAPPED" || cat == "MEDICAL" || cat == "FLOODED" ||
           cat == "SUPPLIES" || cat == "OTHER";
}

void sendJsonDocument(AsyncWebServerRequest* request, int statusCode, const JsonDocument& doc) {
    const size_t len = measureJson(doc);
    String payload;
    if (!payload.reserve(len + 1)) {
        AsyncWebServerResponse* oom =
            request->beginResponse(503, "application/json", "{\"error\":\"Low heap\"}");
        oom->addHeader("Cache-Control", "no-store");
        request->send(oom);
        return;
    }
    serializeJson(doc, payload);
    AsyncWebServerResponse* response =
        request->beginResponse(statusCode, "application/json", payload);
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
}

void sendJsonError(AsyncWebServerRequest* request, int statusCode, const std::string& message) {
    JsonDocument doc;
    doc["error"] = message.c_str();
    sendJsonDocument(request, statusCode, doc);
}

template <typename Item, typename Serializer>
void sendChunkedJsonArray(
    AsyncWebServerRequest* request,
    std::string preamble,
    std::string suffix,
    std::vector<Item>&& items,
    Serializer serializeItem
) {
    struct ArrayStreamState {
        std::vector<Item> items;
        Serializer serializeItem;
        std::string pending;
        size_t pendingOffset = 0;
        size_t nextIndex = 0;
        std::string suffix;
        bool finished = false;
    };

    auto state = std::make_shared<ArrayStreamState>(ArrayStreamState{
        std::move(items),
        serializeItem,
        std::move(preamble),
        0,
        0,
        std::move(suffix),
        false
    });

    AsyncWebServerResponse* response = request->beginChunkedResponse(
        "application/json",
        [state](uint8_t* buffer, size_t maxLen, size_t) -> size_t {
            if (!buffer || maxLen == 0) {
                return 0;
            }

            while (state->pendingOffset >= state->pending.size() && !state->finished) {
                state->pending.clear();
                state->pendingOffset = 0;

                if (state->nextIndex < state->items.size()) {
                    JsonDocument itemDoc;
                    JsonObject obj = itemDoc.to<JsonObject>();
                    state->serializeItem(state->items[state->nextIndex], obj);
                    std::string itemJson;
                    serializeJson(itemDoc, itemJson);
                    if (state->nextIndex > 0) {
                        state->pending.reserve(itemJson.size() + 1);
                        state->pending.push_back(',');
                    }
                    state->pending.append(itemJson);
                    // Release per-item heap strings immediately as each record streams out.
                    state->items[state->nextIndex] = Item{};
                    ++state->nextIndex;
                } else {
                    state->pending = state->suffix;
                    state->finished = true;
                }
            }

            const size_t avail = state->pending.size() - state->pendingOffset;
            if (avail == 0) {
                return 0;
            }

            const size_t toCopy = std::min(maxLen, avail);
            std::memcpy(buffer, state->pending.data() + state->pendingOffset, toCopy);
            state->pendingOffset += toCopy;
            if (state->pendingOffset >= state->pending.size()) {
                std::string().swap(state->pending);
                state->pendingOffset = 0;
            }
            return toCopy;
        }
    );
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
}

void sendIncidentOpResponse(AsyncWebServerRequest* request, const IncidentOpResult& res) {
    switch (res.status) {
        case IncidentOpStatus::OK_CREATED:
        case IncidentOpStatus::OK_DUPLICATE_TOKEN:
        case IncidentOpStatus::OK_UPDATED: {
            JsonDocument outDoc;
            if (res.status == IncidentOpStatus::OK_CREATED ||
                res.status == IncidentOpStatus::OK_DUPLICATE_TOKEN) {
                outDoc["duplicate_token"] = (res.status == IncidentOpStatus::OK_DUPLICATE_TOKEN);
            }
            JsonObject incObj = outDoc["incident"].to<JsonObject>();
            IncidentJson::toJson(res.incident, incObj);
            sendJsonDocument(
                request,
                res.status == IncidentOpStatus::OK_CREATED ? 201 : 200,
                outDoc
            );
            return;
        }
        case IncidentOpStatus::ERR_NOT_FOUND:
            sendJsonError(request, 404, res.message);
            return;
        case IncidentOpStatus::ERR_INVALID_INPUT:
        case IncidentOpStatus::ERR_INVALID_TRANSITION:
            sendJsonError(request, 400, res.message);
            return;
        case IncidentOpStatus::ERR_CAPACITY_FULL:
            sendJsonError(request, 507, res.message);
            return;
        case IncidentOpStatus::ERR_BUSY:
            sendJsonError(request, 503, res.message);
            return;
        case IncidentOpStatus::ERR_STORAGE_FAILED:
        default:
            sendJsonError(request, 500, res.message.empty() ? "Storage error" : res.message);
            return;
    }
}

void accumulateBodyChunk(
    AsyncWebServerRequest* request,
    uint8_t* data,
    size_t len,
    size_t index,
    size_t total
) {
    if (index == 0 && request->_tempObject == nullptr) {
        RawRequestBody* body = static_cast<RawRequestBody*>(std::malloc(sizeof(RawRequestBody)));
        if (!body) {
            request->abort();
            return;
        }
        body->len = 0;
        body->overflow = (total > RescueGridConfig::MAX_HTTP_BODY_BYTES);
        body->buf[0] = '\0';
        request->_tempObject = body;
    }

    RawRequestBody* body = static_cast<RawRequestBody*>(request->_tempObject);
    if (!body || body->overflow) {
        return;
    }

    if (index + len > RescueGridConfig::MAX_HTTP_BODY_BYTES) {
        body->overflow = true;
        return;
    }

    if (len > 0 && data != nullptr) {
        std::memcpy(body->buf + index, data, len);
        if (index + len > body->len) {
            body->len = index + len;
            body->buf[body->len] = '\0';
        }
    }
}

bool consumeJsonBody(
    AsyncWebServerRequest* request,
    JsonDocument& outDoc,
    bool allowEmptyBody
) {
    RawRequestBody* body = static_cast<RawRequestBody*>(request->_tempObject);
    if (!body) {
        if (allowEmptyBody) {
            outDoc.to<JsonObject>();
            return true;
        }
        sendJsonError(request, 400, "Empty request body");
        return false;
    }

    const bool overflow = body->overflow;
    const size_t bodyLen = body->len;
    DeserializationError err = DeserializationError::InvalidInput;
    if (!overflow && bodyLen > 0) {
        err = deserializeJson(outDoc, body->buf, bodyLen);
    }

    std::free(body);
    request->_tempObject = nullptr;

    if (overflow) {
        sendJsonError(request, 413, "Payload exceeds 4096 byte limit");
        return false;
    }
    if (allowEmptyBody && bodyLen == 0) {
        outDoc.to<JsonObject>();
        return true;
    }
    if (err || !outDoc.is<JsonObject>()) {
        sendJsonError(request, 400, "Invalid JSON payload");
        return false;
    }
    return true;
}

bool parseIncidentSubroute(
    const String& url,
    std::string& outId,
    std::string& outAction
) {
    const char* prefix = "/api/incidents/";
    if (!url.startsWith(prefix)) {
        return false;
    }
    std::string rest(url.c_str() + std::strlen(prefix));
    if (rest.empty()) {
        return false;
    }
    const size_t slashPos = rest.find('/');
    if (slashPos == std::string::npos) {
        outId = rest;
        outAction.clear();
        return !outId.empty();
    }
    outId = rest.substr(0, slashPos);
    outAction = rest.substr(slashPos + 1);
    return !outId.empty() && outAction.find('/') == std::string::npos;
}

}  // namespace

HttpServerManager::HttpServerManager(
    WifiApManager& wifiAp,
    PersistenceManager& persistence,
    IncidentManager& incidentManager,
    AuditLogManager& auditLog
)
    : wifiAp_(wifiAp),
      persistence_(persistence),
      incidentManager_(incidentManager),
      auditLog_(auditLog),
      server_(RescueGridConfig::HTTP_PORT) {}

void HttpServerManager::begin() {
    registerCaptivePortalRoutes();
    registerApiRoutes();

    server_.on(AsyncURIMatcher::exact("/dashboard"), HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(LittleFS, "/dashboard.html", "text/html");
    });

    server_.serveStatic("/", LittleFS, "/")
        .setDefaultFile("index.html")
        .setFilter([](AsyncWebServerRequest* request) {
            const String& url = request->url();
            if (url.indexOf("..") >= 0 || url.indexOf("//") >= 0) {
                return false;
            }
            return url == "/" ||
                   url == "/index.html" ||
                   url == "/dashboard" ||
                   url == "/dashboard.html" ||
                   url.startsWith("/css/") ||
                   url.startsWith("/js/");
        });

    server_.onNotFound([](AsyncWebServerRequest* request) {
        if (request->url().startsWith("/api/")) {
            sendJsonError(request, 404, "Endpoint not found");
            return;
        }
        request->redirect("http://192.168.4.1/");
    });

    server_.begin();
    Serial.printf("[HTTP] AsyncWebServer listening on port %u\n", RescueGridConfig::HTTP_PORT);
}

void HttpServerManager::registerCaptivePortalRoutes() {
    auto redirectHome = [](AsyncWebServerRequest* request) {
        request->redirect("http://192.168.4.1/");
    };

    const char* probePaths[] = {
        "/generate_204",
        "/hotspot-detect.html",
        "/library/test/success.html",
        "/connecttest.txt",
        "/canonical.html",
        "/ncsi.txt",
        "/fwlink",
        "/success.txt",
        "/redirect",
        "/mobile/status.php"
    };
    for (const char* path : probePaths) {
        server_.on(path, HTTP_GET, redirectHome);
    }
}

void HttpServerManager::registerApiRoutes() {
    server_.on(AsyncURIMatcher::exact("/api/system"), HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleSystemStatus(request);
    });

    server_.on(AsyncURIMatcher::exact("/api/responders"), HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleListResponders(request);
    });

    server_.on(AsyncURIMatcher::exact("/api/audit"), HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleListAudit(request);
    });

    server_.on(AsyncURIMatcher::exact("/api/incidents"), HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleListIncidents(request);
    });

    server_.on(
        AsyncURIMatcher::exact("/api/incidents"),
        HTTP_POST,
        [this](AsyncWebServerRequest* request) {
            handleCreateIncident(request);
        },
        nullptr,
        accumulateBodyChunk
    );

    server_.on(
        AsyncURIMatcher::prefix("/api/incidents/"),
        HTTP_GET | HTTP_POST | HTTP_PATCH,
        [this](AsyncWebServerRequest* request) {
            handleIncidentSubroute(request);
        },
        nullptr,
        accumulateBodyChunk
    );
}

void HttpServerManager::handleIncidentSubroute(AsyncWebServerRequest* request) {
    auto releaseTempBody = [request]() {
        if (request->_tempObject != nullptr) {
            std::free(request->_tempObject);
            request->_tempObject = nullptr;
        }
    };

    std::string id;
    std::string action;
    if (!parseIncidentSubroute(request->url(), id, action)) {
        releaseTempBody();
        sendJsonError(request, 404, "Endpoint not found");
        return;
    }

    const WebRequestMethodComposite method = request->method();
    if (method == HTTP_GET && action.empty()) {
        releaseTempBody();
        handleGetIncidentDetail(request, id);
        return;
    }
    if (method == HTTP_PATCH && action == "status") {
        handlePatchStatus(request, id);
        return;
    }
    if (method == HTTP_POST && action == "assign") {
        handleAssignResponder(request, id);
        return;
    }
    if (method == HTTP_POST && action == "merge") {
        handleMergeIncident(request, id);
        return;
    }
    if (method == HTTP_POST && action == "verify") {
        handleVerifyIncident(request, id);
        return;
    }

    releaseTempBody();
    sendJsonError(request, 404, "Endpoint or method not supported");
}

void HttpServerManager::handleSystemStatus(AsyncWebServerRequest* request) {
    JsonDocument doc;
    doc["offline_mode"] = true;
    doc["ssid"] = RescueGridConfig::AP_SSID;
    doc["boot_count"] = persistence_.getBootCount();
    doc["uptime_ms"] = millis();
    doc["free_heap"] = ESP.getFreeHeap();
    doc["littlefs_used"] = persistence_.getLittleFsUsedBytes();
    doc["littlefs_total"] = persistence_.getLittleFsTotalBytes();
    doc["connected_clients"] = wifiAp_.getConnectedClients();
    doc["incident_count"] = incidentManager_.getIncidentCount();
    doc["max_incidents"] = RescueGridConfig::MAX_INCIDENTS;
    doc["audit_count"] = auditLog_.getEntryCount();
    sendJsonDocument(request, 200, doc);
}

void HttpServerManager::handleListIncidents(AsyncWebServerRequest* request) {
    std::vector<Incident> list = incidentManager_.getAllIncidentsSorted();
    char preamble[96];
    std::snprintf(
        preamble,
        sizeof(preamble),
        "{\"count\":%u,\"boot_count\":%lu,\"incidents\":[",
        static_cast<unsigned>(list.size()),
        static_cast<unsigned long>(persistence_.getBootCount())
    );

    sendChunkedJsonArray<Incident>(
        request,
        preamble,
        "]}",
        std::move(list),
        [](const Incident& inc, JsonObject obj) {
            IncidentJson::toJson(inc, obj);
        }
    );
}

void HttpServerManager::handleGetIncidentDetail(AsyncWebServerRequest* request, const std::string& id) {
    IncidentDetail detail;
    if (!incidentManager_.getIncidentDetail(id, detail)) {
        sendJsonError(request, 404, "Incident not found");
        return;
    }

    JsonDocument doc;
    JsonObject incObj = doc["incident"].to<JsonObject>();
    IncidentJson::toJson(detail.incident, incObj);

    JsonArray linkedArr = doc["linked_reports"].to<JsonArray>();
    for (const auto& child : detail.linked_reports) {
        JsonObject childObj = linkedArr.add<JsonObject>();
        IncidentJson::toJson(child, childObj);
    }

    JsonArray relArr = doc["related_reports"].to<JsonArray>();
    for (const auto& rel : detail.related_reports) {
        JsonObject relObj = relArr.add<JsonObject>();
        IncidentJson::toJson(rel, relObj);
    }

    sendJsonDocument(request, 200, doc);
}

void HttpServerManager::handleCreateIncident(AsyncWebServerRequest* request) {
    JsonDocument doc;
    if (!consumeJsonBody(request, doc, false)) {
        return;
    }

    IncidentInput input;
    input.client_token = trimBounded(doc["client_token"] | "", 64);
    input.reporter_name = trimBounded(doc["reporter_name"] | "", 48);

    if (doc["location"].is<JsonObject>()) {
        JsonObject loc = doc["location"].as<JsonObject>();
        input.area = trimBounded(loc["area"] | "", 80);
        input.landmark = trimBounded(loc["landmark"] | "", 80);
    } else {
        input.area = trimBounded(doc["area"] | "", 80);
        input.landmark = trimBounded(doc["landmark"] | "", 80);
    }

    input.category = trimBounded(doc["category"] | "", 24);
    for (char& ch : input.category) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }

    const int rawPeople = doc["people_affected"] | 1;
    if (rawPeople < 1) {
        input.people_affected = 1;
    } else if (rawPeople > 999) {
        input.people_affected = 999;
    } else {
        input.people_affected = static_cast<uint16_t>(rawPeople);
    }

    if (doc["vulnerability"].is<JsonArray>()) {
        for (JsonVariant v : doc["vulnerability"].as<JsonArray>()) {
            std::string tag = trimBounded(v.as<const char*>(), 24);
            if (!tag.empty()) {
                for (char& ch : tag) {
                    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                }
                input.vulnerability.push_back(std::move(tag));
                if (input.vulnerability.size() >= 6) {
                    break;
                }
            }
        }
    }

    input.immediate_danger = doc["immediate_danger"] | false;
    input.description = trimBounded(doc["description"] | "", 400);

    if (input.area.empty()) {
        sendJsonError(request, 400, "location.area is required");
        return;
    }
    if (!isValidCategory(input.category)) {
        sendJsonError(request, 400, "category must be TRAPPED, MEDICAL, FLOODED, SUPPLIES, or OTHER");
        return;
    }

    const IncidentOpResult res = incidentManager_.createOrGetIdempotent(input);
    sendIncidentOpResponse(request, res);
}

void HttpServerManager::handlePatchStatus(AsyncWebServerRequest* request, const std::string& id) {
    JsonDocument doc;
    if (!consumeJsonBody(request, doc, false)) {
        return;
    }

    const std::string nextStatus = trimBounded(doc["status"] | "", 24);
    const std::string notes = trimBounded(doc["resolution_notes"] | "", 300);
    const std::string confidence = trimBounded(doc["confidence"] | "", 24);

    if (nextStatus.empty()) {
        sendJsonError(request, 400, "status is required");
        return;
    }

    const IncidentOpResult res =
        incidentManager_.transitionStatus(id, nextStatus, notes, confidence);
    sendIncidentOpResponse(request, res);
}

void HttpServerManager::handleAssignResponder(AsyncWebServerRequest* request, const std::string& id) {
    JsonDocument doc;
    if (!consumeJsonBody(request, doc, false)) {
        return;
    }

    std::string team = trimBounded(doc["assigned_team"] | "", 48);
    if (team.empty()) {
        team = trimBounded(doc["team"] | "", 48);
    }

    const IncidentOpResult res = incidentManager_.assignResponder(id, team);
    sendIncidentOpResponse(request, res);
}

void HttpServerManager::handleMergeIncident(AsyncWebServerRequest* request, const std::string& id) {
    JsonDocument doc;
    if (!consumeJsonBody(request, doc, false)) {
        return;
    }

    const std::string parentId = trimBounded(doc["parent_id"] | "", 32);
    const IncidentOpResult res = incidentManager_.mergeIncident(id, parentId);
    sendIncidentOpResponse(request, res);
}

void HttpServerManager::handleVerifyIncident(AsyncWebServerRequest* request, const std::string& id) {
    JsonDocument doc;
    if (!consumeJsonBody(request, doc, true)) {
        return;
    }

    const IncidentOpResult res = incidentManager_.verifyIncident(id);
    sendIncidentOpResponse(request, res);
}

void HttpServerManager::handleListResponders(AsyncWebServerRequest* request) {
    const std::vector<ResponderInfo> responders = incidentManager_.getResponders();

    JsonDocument doc;
    doc["count"] = responders.size();
    JsonArray arr = doc["responders"].to<JsonArray>();
    for (const auto& r : responders) {
        JsonObject obj = arr.add<JsonObject>();
        obj["name"] = r.name.c_str();
        obj["role"] = r.role.c_str();
        obj["available"] = r.available;
        IncidentJson::writeOptionalString(obj, "assigned_incident_id", r.assigned_incident_id);
    }

    sendJsonDocument(request, 200, doc);
}

void HttpServerManager::handleListAudit(AsyncWebServerRequest* request) {
    size_t limit = 50;
    if (request->hasParam("limit")) {
        const long parsed = request->getParam("limit")->value().toInt();
        if (parsed > 0) {
            limit = static_cast<size_t>(parsed);
            if (limit > RescueGridConfig::MAX_AUDIT_ENTRIES) {
                limit = RescueGridConfig::MAX_AUDIT_ENTRIES;
            }
        }
    }

    std::vector<AuditEntry> entries = auditLog_.getRecentEntries(limit);
    char preamble[96];
    std::snprintf(
        preamble,
        sizeof(preamble),
        "{\"count\":%u,\"total_buffered\":%u,\"entries\":[",
        static_cast<unsigned>(entries.size()),
        static_cast<unsigned>(auditLog_.getEntryCount())
    );

    sendChunkedJsonArray<AuditEntry>(
        request,
        preamble,
        "]}",
        std::move(entries),
        [](const AuditEntry& e, JsonObject obj) {
            obj["ts_ms"] = e.ts_ms;
            obj["boot_epoch"] = e.boot_epoch;
            obj["action"] = e.action.c_str();
            obj["incident_id"] = e.incident_id.c_str();
            obj["actor"] = e.actor.c_str();
            obj["details"] = e.details.c_str();
        }
    );
}
