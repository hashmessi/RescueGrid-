#include "persistence.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <cstdio>
#include <cstdlib>
#include "../config.h"
#include "../models/incident_json.h"
#include "buffered_file_print.h"

namespace {
uint32_t parseIncidentNumericId(const std::string& id) {
    if (id.rfind("INC-", 0) != 0 || id.size() <= 4) {
        return 0;
    }
    return static_cast<uint32_t>(std::strtoul(id.c_str() + 4, nullptr, 10));
}
}  // namespace

bool PersistenceManager::begin() {
    if (!LittleFS.begin(true)) {
        Serial.println("[STORAGE] LittleFS mount failed");
        return false;
    }

    if (!prefs_.begin(RescueGridConfig::NVS_NAMESPACE, false)) {
        Serial.println("[STORAGE] Preferences begin failed");
        return false;
    }

    bootCount_ = prefs_.getUInt("boot_count", 0) + 1;
    prefs_.putUInt("boot_count", bootCount_);

    nextId_ = prefs_.getUInt("next_id", 1);
    if (nextId_ == 0) {
        nextId_ = 1;
        prefs_.putUInt("next_id", nextId_);
    }

    String storedPin = prefs_.getString("coord_pin", "");
    if (storedPin.isEmpty()) {
        coordinatorPin_ = RescueGridConfig::DEFAULT_COORDINATOR_PIN;
        prefs_.putString("coord_pin", coordinatorPin_.c_str());
    } else {
        coordinatorPin_ = storedPin.c_str();
    }

    initialized_ = true;
    Serial.printf("[STORAGE] Boot #%u, next_id=%u, LittleFS=%u/%u bytes\n",
                  static_cast<unsigned>(bootCount_),
                  static_cast<unsigned>(nextId_),
                  static_cast<unsigned>(LittleFS.usedBytes()),
                  static_cast<unsigned>(LittleFS.totalBytes()));
    return true;
}

std::string PersistenceManager::allocateIncidentId() {
    char buf[20];
    std::snprintf(buf, sizeof(buf), "INC-%04u", static_cast<unsigned>(nextId_));
    nextId_++;
    if (initialized_) {
        prefs_.putUInt("next_id", nextId_);
    }
    return std::string(buf);
}

bool PersistenceManager::loadFromPath(const char* path, std::vector<Incident>& out) const {
    File file = LittleFS.open(path, "r");
    if (!file) {
        return false;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, file);
    file.close();
    if (err) {
        Serial.printf("[STORAGE] JSON parse error in %s: %s\n", path, err.c_str());
        return false;
    }

    JsonArrayConst arr;
    if (doc["incidents"].is<JsonArrayConst>()) {
        arr = doc["incidents"].as<JsonArrayConst>();
    } else if (doc.is<JsonArrayConst>()) {
        arr = doc.as<JsonArrayConst>();
    } else {
        Serial.printf("[STORAGE] Unexpected JSON root in %s\n", path);
        return false;
    }

    out.clear();
    for (JsonObjectConst item : arr) {
        if (out.size() >= RescueGridConfig::MAX_INCIDENTS) {
            break;
        }
        Incident inc;
        if (IncidentJson::fromJson(item, inc)) {
            out.push_back(std::move(inc));
        }
    }
    return true;
}

void PersistenceManager::syncNextIdWithIncidents(const std::vector<Incident>& incidents) {
    uint32_t maxExisting = 0;
    for (const auto& inc : incidents) {
        const uint32_t num = parseIncidentNumericId(inc.id);
        if (num > maxExisting) {
            maxExisting = num;
        }
    }
    if (maxExisting >= nextId_) {
        nextId_ = maxExisting + 1;
        if (initialized_) {
            prefs_.putUInt("next_id", nextId_);
        }
    }
}

bool PersistenceManager::replayWalFromPath(const char* path, std::vector<Incident>& out) const {
    File file = LittleFS.open(path, "r");
    if (!file) {
        return false;
    }

    constexpr size_t kMaxWalLineBytes = 4096;
    char chunk[512];
    std::string line;
    line.reserve(512);
    bool lineTooLong = false;
    size_t replayed = 0;

    auto processLine = [&](const std::string& rawLine) {
        size_t start = 0;
        while (start < rawLine.size() &&
               (rawLine[start] == ' ' || rawLine[start] == '\t' || rawLine[start] == '\r')) {
            ++start;
        }
        size_t end = rawLine.size();
        while (end > start &&
               (rawLine[end - 1] == ' ' || rawLine[end - 1] == '\t' || rawLine[end - 1] == '\r')) {
            --end;
        }
        if (start >= end) {
            return;
        }

        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, rawLine.data() + start, end - start);
        if (err || !doc.is<JsonObjectConst>()) {
            Serial.printf("[STORAGE] Skipping incomplete WAL line in %s: %s\n", path, err.c_str());
            return;
        }

        Incident inc;
        if (!IncidentJson::fromJson(doc.as<JsonObjectConst>(), inc)) {
            return;
        }

        for (auto& existing : out) {
            if (existing.id == inc.id) {
                existing = inc;
                ++replayed;
                return;
            }
        }
        if (out.size() < RescueGridConfig::MAX_INCIDENTS) {
            out.push_back(std::move(inc));
            ++replayed;
        }
    };

    while (file.available()) {
        const size_t n = file.read(reinterpret_cast<uint8_t*>(chunk), sizeof(chunk));
        if (n == 0) {
            break;
        }
        for (size_t i = 0; i < n; ++i) {
            const char ch = chunk[i];
            if (ch == '\n') {
                if (!lineTooLong) {
                    processLine(line);
                }
                line.clear();
                lineTooLong = false;
            } else if (!lineTooLong) {
                if (line.size() < kMaxWalLineBytes) {
                    line.push_back(ch);
                } else {
                    lineTooLong = true;
                    line.clear();
                }
            }
        }
    }

    if (!lineTooLong && !line.empty()) {
        processLine(line);
    }

    file.close();
    Serial.printf("[STORAGE] Replayed %u WAL records from %s\n",
                  static_cast<unsigned>(replayed), path);
    return true;
}

bool PersistenceManager::loadIncidents(std::vector<Incident>& out) {
    out.clear();
    walCount_ = 0;

    bool loadedBase = false;
    if (LittleFS.exists(RescueGridConfig::INCIDENTS_FILE)) {
        if (loadFromPath(RescueGridConfig::INCIDENTS_FILE, out)) {
            loadedBase = true;
            Serial.printf("[STORAGE] Loaded %u incidents from %s\n",
                          static_cast<unsigned>(out.size()), RescueGridConfig::INCIDENTS_FILE);
        }
    }

    if (!loadedBase && LittleFS.exists(RescueGridConfig::INCIDENTS_TMP_FILE)) {
        if (loadFromPath(RescueGridConfig::INCIDENTS_TMP_FILE, out)) {
            if (LittleFS.exists(RescueGridConfig::INCIDENTS_FILE)) {
                LittleFS.remove(RescueGridConfig::INCIDENTS_FILE);
            }
            LittleFS.rename(RescueGridConfig::INCIDENTS_TMP_FILE, RescueGridConfig::INCIDENTS_FILE);
            loadedBase = true;
            Serial.printf("[STORAGE] Recovered %u incidents from %s\n",
                          static_cast<unsigned>(out.size()), RescueGridConfig::INCIDENTS_TMP_FILE);
        }
    }

    if (LittleFS.exists(RescueGridConfig::INCIDENTS_WAL_FILE)) {
        replayWalFromPath(RescueGridConfig::INCIDENTS_WAL_FILE, out);
        saveIncidents(out);
    }

    syncNextIdWithIncidents(out);
    return true;
}

bool PersistenceManager::appendIncident(const Incident& incident, const std::vector<Incident>& allIncidents) {
    if (walCount_ + 1 >= RescueGridConfig::MAX_WAL_ENTRIES_BEFORE_COMPACT) {
        return saveIncidents(allIncidents);
    }

    File wal = LittleFS.open(RescueGridConfig::INCIDENTS_WAL_FILE, "a");
    if (!wal) {
        Serial.println("[STORAGE] Failed to open incidents.wal; falling back to snapshot");
        return saveIncidents(allIncidents);
    }

    BufferedFilePrint<1024> writer(wal);
    JsonDocument itemDoc;
    JsonObject obj = itemDoc.to<JsonObject>();
    IncidentJson::toJson(incident, obj);
    const size_t written = serializeJson(itemDoc, writer);
    const size_t nlWritten = writer.write(static_cast<uint8_t>('\n'));
    const bool ok = writer.flushBuffer() && writer.ok() && (wal.getWriteError() == 0);
    wal.close();

    if (written == 0 || nlWritten == 0 || !ok) {
        Serial.println("[STORAGE] WAL append failed; falling back to snapshot");
        return saveIncidents(allIncidents);
    }

    ++walCount_;
    return true;
}

bool PersistenceManager::saveIncidents(const std::vector<Incident>& incidents) {
    const size_t limit = incidents.size() < RescueGridConfig::MAX_INCIDENTS
                             ? incidents.size()
                             : RescueGridConfig::MAX_INCIDENTS;

    File tmp = LittleFS.open(RescueGridConfig::INCIDENTS_TMP_FILE, "w");
    if (!tmp) {
        Serial.println("[STORAGE] Failed to open temp file for atomic write");
        return false;
    }

    BufferedFilePrint<1024> writer(tmp);
    writer.print("{\"incidents\":[");
    for (size_t i = 0; i < limit && !tmp.getWriteError(); ++i) {
        if (i > 0) {
            writer.write(static_cast<uint8_t>(','));
        }
        JsonDocument itemDoc;
        JsonObject obj = itemDoc.to<JsonObject>();
        IncidentJson::toJson(incidents[i], obj);
        if (serializeJson(itemDoc, writer) == 0) {
            break;
        }
    }
    writer.print("]}");
    const bool flushed = writer.flushBuffer();
    const bool ok = flushed && writer.ok() && (tmp.getWriteError() == 0);
    const size_t written = writer.bytesFlushed();
    const size_t expected = writer.bytesAttempted();
    tmp.close();

    if (!ok) {
        Serial.printf("[STORAGE] Incomplete temp write (%u/%u bytes); aborting rename\n",
                      static_cast<unsigned>(written), static_cast<unsigned>(expected));
        LittleFS.remove(RescueGridConfig::INCIDENTS_TMP_FILE);
        return false;
    }

    if (LittleFS.exists(RescueGridConfig::INCIDENTS_FILE) &&
        !LittleFS.remove(RescueGridConfig::INCIDENTS_FILE)) {
        Serial.println("[STORAGE] Failed to remove old incidents.json before rename");
        return false;
    }

    if (!LittleFS.rename(RescueGridConfig::INCIDENTS_TMP_FILE, RescueGridConfig::INCIDENTS_FILE)) {
        Serial.println("[STORAGE] Atomic rename failed");
        return false;
    }

    if (LittleFS.exists(RescueGridConfig::INCIDENTS_WAL_FILE)) {
        LittleFS.remove(RescueGridConfig::INCIDENTS_WAL_FILE);
    }
    walCount_ = 0;

    return true;
}

size_t PersistenceManager::getLittleFsUsedBytes() const {
    return LittleFS.usedBytes();
}

size_t PersistenceManager::getLittleFsTotalBytes() const {
    return LittleFS.totalBytes();
}
