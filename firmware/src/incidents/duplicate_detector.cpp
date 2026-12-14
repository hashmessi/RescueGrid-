#include "duplicate_detector.h"

#include <algorithm>

namespace DuplicateDetector {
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

bool containsId(const std::vector<std::string>& ids, const std::string& target) {
    return std::find(ids.begin(), ids.end(), target) != ids.end();
}

}  // namespace

std::string normalizeLocationText(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool pending_space = false;

    for (unsigned char ch : text) {
        if (ch >= 'A' && ch <= 'Z') {
            if (pending_space && !out.empty()) {
                out.push_back(' ');
            }
            out.push_back(static_cast<char>(ch + ('a' - 'A')));
            pending_space = false;
        } else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
            if (pending_space && !out.empty()) {
                out.push_back(' ');
            }
            out.push_back(static_cast<char>(ch));
            pending_space = false;
        } else {
            pending_space = true;
        }
    }

    return out;
}

std::string buildLocationKey(const IncidentLocation& loc) {
    return normalizeLocationText(loc.area) + "|" + normalizeLocationText(loc.landmark);
}

DuplicateCheckResult detectDuplicate(const Incident& incoming,
                                     const std::vector<Incident>& existing) {
    DuplicateCheckResult result;

    const std::string incoming_area = normalizeLocationText(incoming.location.area);
    if (incoming_area.empty()) {
        return result;
    }

    const std::string incoming_key = buildLocationKey(incoming.location);
    const std::string incoming_category = toUpperAsciiTrimmed(incoming.category);

    for (const auto& ex : existing) {
        if (ex.id.empty() || ex.id == incoming.id) {
            continue;
        }
        if (toUpperAsciiTrimmed(ex.status) == "RESOLVED") {
            continue;
        }
        if (!ex.parent_id.empty()) {
            continue;
        }
        if (buildLocationKey(ex.location) != incoming_key) {
            continue;
        }

        if (toUpperAsciiTrimmed(ex.category) == incoming_category) {
            if (result.possible_duplicate_of.empty()) {
                result.possible_duplicate_of = ex.id;
            }
        } else {
            if (!containsId(result.related_ids, ex.id)) {
                result.related_ids.push_back(ex.id);
            }
        }
    }

    return result;
}

}  // namespace DuplicateDetector
