#pragma once

#include <string>
#include <vector>
#include "../models/incident.h"

namespace PriorityEngine {

struct PriorityResult {
    std::string severity;
    std::vector<std::string> reasons;
};

/**
 * Evaluates incident urgency (P0-P3) and accumulates all matching
 * human-readable reasons. Confidence never downgrades severity.
 */
PriorityResult evaluatePriority(const Incident& inc);

}  // namespace PriorityEngine
