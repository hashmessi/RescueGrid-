#include "piezo_detector.h"

namespace rescuegrid {
namespace {
constexpr int16_t kAdcMax = 4095;
}  // namespace

PiezoDetector::PiezoDetector() : PiezoDetector(Config{}) {}

PiezoDetector::PiezoDetector(const Config& config) : config_(config) {
    // Defensive clamps: a zero-knock cadence or a zero-length mask would make
    // the machine either fire on every sample or double-count one strike.
    if (config_.knocks_required == 0) {
        config_.knocks_required = 1;
    }
    if (config_.mask_window_ms == 0) {
        config_.mask_window_ms = 1;
    }
    if (config_.burst_window_ms <= config_.mask_window_ms) {
        config_.burst_window_ms = config_.mask_window_ms + 1;
    }
}

void PiezoDetector::setMuted(bool muted) {
    if (muted_ == muted) {
        return;
    }
    muted_ = muted;
    if (muted_) {
        // Drop the half-finished burst: strikes heard before the siren are not
        // evidence that a second survivor is knocking now.
        burst_active_ = false;
        knocks_ = 0;
    }
}

void PiezoDetector::reset() {
    burst_active_ = false;
    burst_started_ms_ = 0;
    has_last_strike_ = false;
    last_strike_ms_ = 0;
    knocks_ = 0;
}

void PiezoDetector::closeBurstIfStale(uint32_t now_ms) {
    if (!burst_active_) {
        return;
    }
    if (static_cast<uint32_t>(now_ms - burst_started_ms_) > config_.burst_window_ms) {
        burst_active_ = false;
        knocks_ = 0;
    }
}

PiezoDetector::Result PiezoDetector::feed(int16_t sample, uint32_t now_ms) {
    if (muted_) {
        return Result::NONE;
    }

    // The disc output is bipolar; the ADC clips the negative half at 0, so only
    // positive peaks are visible. That is fine for strike detection.
    if (sample > kAdcMax) {
        sample = kAdcMax;
    }
    if (sample < 0) {
        sample = 0;
    }

    closeBurstIfStale(now_ms);

    if (sample < config_.knock_threshold) {
        return Result::NONE;
    }

    // Still inside the ring-down of the strike we already counted.
    if (has_last_strike_ &&
        static_cast<uint32_t>(now_ms - last_strike_ms_) < config_.mask_window_ms) {
        return Result::NONE;
    }

    if (!burst_active_) {
        burst_active_ = true;
        burst_started_ms_ = now_ms;
        knocks_ = 0;
    }

    has_last_strike_ = true;
    last_strike_ms_ = now_ms;
    if (knocks_ < 255) {
        ++knocks_;
    }

    if (knocks_ < config_.knocks_required) {
        return Result::KNOCK;
    }

    const bool in_cooldown =
        triggered_before_ &&
        static_cast<uint32_t>(now_ms - last_trigger_ms_) < config_.cooldown_ms;

    burst_active_ = false;
    knocks_ = 0;

    if (in_cooldown) {
        return Result::NONE;
    }

    triggered_before_ = true;
    last_trigger_ms_ = now_ms;
    return Result::TRIGGER;
}

}  // namespace rescuegrid
