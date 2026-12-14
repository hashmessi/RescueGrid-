#pragma once

#include <string>
#include <vector>
#include "../models/incident.h"

namespace DuplicateDetector {

struct DuplicateCheckResult {
    std::string possible_duplicate_of;
    std::vector<std::string> related_ids;
};

/**
 * Normalizes location text by lowercasing ASCII letters, replacing
 * punctuation/whitespace with single spaces, and trimming edges.
 */
std::string normalizeLocationText(const std::string& text);

/**
 * Builds a normalized location key in the form "<area>|<landmark>".
 */
std::string buildLocationKey(const IncidentLocation& loc);

/**
 * Checks an incoming incident against existing active top-level incidents
 * for same-location duplicate candidates and cross-category related incidents.
 */
DuplicateCheckResult detectDuplicate(const Incident& incoming,
                                     const std::vector<Incident>& existing);

}  // namespace DuplicateDetector
