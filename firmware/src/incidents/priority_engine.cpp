#include "priority_engine.h"

namespace PriorityEngine {
namespace {

std::string toUpperAsciiTrimmed(const std::string& input) {
    size_t start = 0;
    while (start < input.size() &&
           (input[start] == ' ' || input[start] == '\t' ||
            input[start] == '\r' || input[start] == '\n')) {
        ++start;
    }

    size_t end = input.size();
    while (end > start &&
           (input[end - 1] == ' ' || input[end - 1] == '\t' ||
            input[end - 1] == '\r' || input[end - 1] == '\n')) {
        --end;
    }

    std::string out;
    out.reserve(end - start);
    for (size_t i = start; i < end; ++i) {
        unsigned char ch = static_cast<unsigned char>(input[i]);
        if (ch >= 'a' && ch <= 'z') {
            out.push_back(static_cast<char>(ch - ('a' - 'A')));
        } else {
            out.push_back(static_cast<char>(ch));
        }
    }
    return out;
}

std::vector<std::string> collectVulnerabilities(const std::vector<std::string>& raw) {
    std::vector<std::string> result;
    for (const auto& entry : raw) {
        std::string cleaned = toUpperAsciiTrimmed(entry);
        if (!cleaned.empty()) {
            result.push_back(cleaned);
        }
    }
    return result;
}

std::string joinStrings(const std::vector<std::string>& items, const char* separator) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) {
            out += separator;
        }
        out += items[i];
    }
    return out;
}

}  // namespace

PriorityResult evaluatePriority(const Incident& inc) {
    PriorityResult result;
    const std::string cat = toUpperAsciiTrimmed(inc.category);
    const std::vector<std::string> vulnerabilities = collectVulnerabilities(inc.vulnerability);
    const bool has_vulnerability = !vulnerabilities.empty();

    if (inc.immediate_danger) {
        result.reasons.emplace_back("Immediate danger reported");
    }
    if (cat == "MEDICAL") {
        result.reasons.emplace_back("Medical emergency reported");
    }
    if (cat == "TRAPPED") {
        result.reasons.emplace_back("Trapped person(s) reported");
    }
    if (cat == "FLOODED") {
        result.reasons.emplace_back("Flooding reported");
    }
    if (has_vulnerability) {
        result.reasons.push_back("Vulnerable person(s): " + joinStrings(vulnerabilities, ", "));
    }
    if (inc.people_affected >= 4) {
        result.reasons.push_back(std::to_string(inc.people_affected) + " people affected (4+)");
    } else if (inc.people_affected >= 2) {
        result.reasons.push_back(std::to_string(inc.people_affected) + " people affected");
    }

    const bool is_p0 = inc.immediate_danger ||
                       (cat == "MEDICAL") ||
                       (cat == "TRAPPED" && has_vulnerability);
    const bool is_p1 = (cat == "TRAPPED") ||
                       has_vulnerability ||
                       (inc.people_affected >= 4);
    const bool is_p2 = (cat == "FLOODED") ||
                       (inc.people_affected >= 2);

    if (is_p0) {
        result.severity = "P0";
    } else if (is_p1) {
        result.severity = "P1";
    } else if (is_p2) {
        result.severity = "P2";
    } else {
        result.severity = "P3";
    }

    if (result.reasons.empty()) {
        result.reasons.emplace_back("Standard support request");
    }

    return result;
}

}  // namespace PriorityEngine
