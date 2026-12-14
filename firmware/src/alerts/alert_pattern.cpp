#include "alert_pattern.h"

namespace rescuegrid {
namespace {

// P0: fast two-tone sweep with almost no gap. Deliberately unpleasant, and
// short enough (under a second per cycle) to read as an alarm, not a melody.
constexpr ToneStep kCriticalPattern[] = {
    {2200, 170},
    {0, 70},
    {2900, 170},
    {0, 70},
    {2200, 120},
    {0, 460},
};

// P1: a calm double chime every ~2 s. Noticeable across a room, does not
// compete with the P0 siren, does not wear out a coordinator's patience.
constexpr ToneStep kAttentionPattern[] = {
    {1750, 90},
    {0, 90},
    {1750, 90},
    {0, 1500},
};

template <std::size_t N>
constexpr std::size_t lengthOf(const ToneStep (&)[N]) {
    return N;
}

}  // namespace

namespace AlertPattern {

const ToneStep* patternFor(AlertLevel level, std::size_t& out_length) {
    switch (level) {
        case AlertLevel::CRITICAL:
            out_length = lengthOf(kCriticalPattern);
            return kCriticalPattern;
        case AlertLevel::ATTENTION:
            out_length = lengthOf(kAttentionPattern);
            return kAttentionPattern;
        case AlertLevel::NONE:
            break;
    }
    out_length = 0;
    return nullptr;
}

}  // namespace AlertPattern

void AlertSequencer::select(AlertLevel level, uint32_t now_ms) {
    if (level == level_) {
        return;  // keep playing where we are, do not restart the cycle
    }

    level_ = level;
    steps_ = AlertPattern::patternFor(level, length_);
    index_ = 0;
    step_started_ms_ = now_ms;

    if (steps_ == nullptr || length_ == 0) {
        current_step_ = ToneStep{};
        return;
    }
    current_step_ = steps_[0];
}

bool AlertSequencer::tick(uint32_t now_ms, ToneStep& out_step) {
    if (steps_ == nullptr || length_ == 0) {
        return false;
    }

    const uint16_t duration = current_step_.duration_ms == 0 ? 1 : current_step_.duration_ms;
    const uint32_t elapsed = static_cast<uint32_t>(now_ms - step_started_ms_);
    if (elapsed < duration) {
        return false;
    }

    index_ = (index_ + 1) % length_;
    current_step_ = steps_[index_];
    out_step = current_step_;

    // Anchor to the step boundary so a slightly laggy loop bends the pattern
    // instead of stretching it; a stall of more than one whole step resyncs.
    step_started_ms_ = (elapsed >= 2u * duration) ? now_ms : step_started_ms_ + duration;
    return true;
}

}  // namespace rescuegrid
