#include "audit_log.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include "../config.h"
#include "buffered_file_print.h"

namespace {

void populateAuditJson(const AuditEntry& entry, JsonDocument& doc) {
    doc["ts_ms"] = entry.ts_ms;
    doc["boot_epoch"] = entry.boot_epoch;
    doc["action"] = entry.action;
    doc["incident_id"] = entry.incident_id;
    doc["actor"] = entry.actor;
    doc["details"] = entry.details;
}

}  // namespace

AuditLogManager::~AuditLogManager() {
    if (mutex_ != nullptr) {
        vSemaphoreDelete(mutex_);
        mutex_ = nullptr;
    }
}

bool AuditLogManager::begin() {
    if (mutex_ == nullptr) {
        mutex_ = xSemaphoreCreateMutex();
        if (mutex_ == nullptr) {
            Serial.println("[AUDIT] Failed to create mutex");
            return false;
        }
    }

    if (!LittleFS.begin(true)) {
        Serial.println("[AUDIT] LittleFS mount failed");
        return false;
    }

    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        Serial.println("[AUDIT] Failed to acquire mutex in begin");
        return false;
    }

    entries_.clear();

    if (LittleFS.exists(RescueGridConfig::AUDIT_FILE)) {
        loadFromPath(RescueGridConfig::AUDIT_FILE);
    } else if (LittleFS.exists(RescueGridConfig::AUDIT_TMP_FILE)) {
        // Recover from an interrupted compaction right after removing AUDIT_FILE.
        if (loadFromPath(RescueGridConfig::AUDIT_TMP_FILE)) {
            LittleFS.rename(RescueGridConfig::AUDIT_TMP_FILE, RescueGridConfig::AUDIT_FILE);
        }
    }

    initialized_ = true;
    const size_t loadedCount = entries_.size();
    xSemaphoreGive(mutex_);

    Serial.printf("[AUDIT] Loaded %u audit entries\n", static_cast<unsigned>(loadedCount));
    return true;
}

bool AuditLogManager::loadFromPath(const char* path) {
    File file = LittleFS.open(path, "r");
    if (!file) {
        return false;
    }

    constexpr size_t kMaxLineBytes = 1024;
    char chunk[512];
    std::string line;
    line.reserve(256);
    bool lineTooLong = false;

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
        if (err || !doc.is<JsonObject>()) {
            Serial.printf("[AUDIT] Skipping malformed JSON line in %s: %s\n", path, err.c_str());
            return;
        }

        AuditEntry entry;
        entry.ts_ms = doc["ts_ms"] | static_cast<uint32_t>(0);
        entry.boot_epoch = doc["boot_epoch"] | static_cast<uint32_t>(0);
        entry.action = doc["action"] | "";
        entry.incident_id = doc["incident_id"] | "";
        entry.actor = doc["actor"] | "";
        entry.details = doc["details"] | "";

        entries_.push_back(std::move(entry));
        while (entries_.size() > RescueGridConfig::MAX_AUDIT_ENTRIES) {
            entries_.pop_front();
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
                } else {
                    Serial.printf("[AUDIT] Skipping oversized JSON line in %s\n", path);
                }
                line.clear();
                lineTooLong = false;
            } else if (!lineTooLong) {
                if (line.size() < kMaxLineBytes) {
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
    return true;
}

bool AuditLogManager::appendEntryToFile(const AuditEntry& entry) const {
    File file = LittleFS.open(RescueGridConfig::AUDIT_FILE, "a");
    if (!file) {
        Serial.println("[AUDIT] Failed to open audit.jsonl for append");
        return false;
    }

    BufferedFilePrint<512> writer(file);
    JsonDocument doc;
    populateAuditJson(entry, doc);
    const size_t written = serializeJson(doc, writer);
    const size_t nlWritten = writer.write(static_cast<uint8_t>('\n'));
    const bool ok = writer.flushBuffer() && writer.ok() && (file.getWriteError() == 0);
    file.close();

    if (written == 0 || nlWritten == 0 || !ok) {
        Serial.println("[AUDIT] Failed to write audit line");
        return false;
    }
    return true;
}

bool AuditLogManager::compactFile() const {
    File tmp = LittleFS.open(RescueGridConfig::AUDIT_TMP_FILE, "w");
    if (!tmp) {
        Serial.println("[AUDIT] Failed to open temp file for compaction");
        return false;
    }

    BufferedFilePrint<1024> writer(tmp);
    for (const auto& entry : entries_) {
        JsonDocument doc;
        populateAuditJson(entry, doc);
        if (serializeJson(doc, writer) == 0 || writer.write(static_cast<uint8_t>('\n')) == 0) {
            Serial.println("[AUDIT] Failed to write entry during compaction");
            tmp.close();
            LittleFS.remove(RescueGridConfig::AUDIT_TMP_FILE);
            return false;
        }
    }

    const bool ok = writer.flushBuffer() && writer.ok() && (tmp.getWriteError() == 0);
    tmp.close();
    if (!ok) {
        Serial.println("[AUDIT] Failed to flush compacted audit log");
        LittleFS.remove(RescueGridConfig::AUDIT_TMP_FILE);
        return false;
    }

    if (LittleFS.exists(RescueGridConfig::AUDIT_FILE) &&
        !LittleFS.remove(RescueGridConfig::AUDIT_FILE)) {
        Serial.println("[AUDIT] Failed to remove old audit.jsonl before rename");
        return false;
    }

    if (!LittleFS.rename(RescueGridConfig::AUDIT_TMP_FILE, RescueGridConfig::AUDIT_FILE)) {
        Serial.println("[AUDIT] Atomic rename failed during compaction");
        return false;
    }

    return true;
}

bool AuditLogManager::recordEvent(
    uint32_t bootEpoch,
    const std::string& action,
    const std::string& incidentId,
    const std::string& actor,
    const std::string& details
) {
    if (!initialized_ || mutex_ == nullptr) {
        Serial.println("[AUDIT] recordEvent called before begin()");
        return false;
    }

    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        Serial.println("[AUDIT] Mutex timeout in recordEvent");
        return false;
    }

    AuditEntry entry;
    entry.ts_ms = millis();
    entry.boot_epoch = bootEpoch;
    entry.action = action;
    entry.incident_id = incidentId;
    entry.actor = actor;
    entry.details = details;

    entries_.push_back(std::move(entry));

    bool persisted = false;
    if (entries_.size() > RescueGridConfig::MAX_AUDIT_ENTRIES) {
        while (entries_.size() > RescueGridConfig::MAX_AUDIT_ENTRIES) {
            entries_.pop_front();
        }
        persisted = compactFile();
    } else {
        persisted = appendEntryToFile(entries_.back());
        if (!persisted) {
            entries_.pop_back();
        }
    }

    xSemaphoreGive(mutex_);
    return persisted;
}

std::vector<AuditEntry> AuditLogManager::getRecentEntries(size_t limit) const {
    std::vector<AuditEntry> out;
    if (limit == 0 || mutex_ == nullptr) {
        return out;
    }

    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(2000)) != pdTRUE) {
        return out;
    }

    const size_t count = entries_.size() < limit ? entries_.size() : limit;
    out.reserve(count);

    size_t collected = 0;
    for (auto it = entries_.rbegin(); it != entries_.rend() && collected < count; ++it, ++collected) {
        out.push_back(*it);
    }

    xSemaphoreGive(mutex_);
    return out;
}

size_t AuditLogManager::getEntryCount() const {
    size_t count = 0;
    if (mutex_ != nullptr && xSemaphoreTake(mutex_, pdMS_TO_TICKS(1000)) == pdTRUE) {
        count = entries_.size();
        xSemaphoreGive(mutex_);
    }
    return count;
}
