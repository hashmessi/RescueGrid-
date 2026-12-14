#pragma once

#include <cstddef>
#include <cstdint>

namespace rescuegrid {

/**
 * How badly the node needs a human right now, derived from the highest
 * unacknowledged incident severity sitting in the store.
 */
enum class AlertLevel : uint8_t {
    NONE = 0,       // nothing unacknowledged, stay silent
    ATTENTION = 1,  // P1 waiting for a coordinator
    CRITICAL = 2    // P0 waiting for a coordinator
};

/** One slice of a tone pattern. freq_hz == 0 means silence. */
struct ToneStep {
    uint16_t freq_hz = 0;
    uint16_t duration_ms = 0;
};

namespace AlertPattern {
/** Pattern for a level, or nullptr/length 0 for AlertLevel::NONE. */
const ToneStep* patternFor(AlertLevel level, std::size_t& out_length);
}  // namespace AlertPattern

/**
 * Non-blocking pattern player: call tick() from loop(), never block.
 *
 * Pure C++ on purpose (no <Arduino.h>), so the timing behaviour is unit
 * testable: a step is only emitted when its duration has actually elapsed.
 */
class AlertSequencer {
public:
    /** Switch level; emits the first step immediately when the level changes. */
    void select(AlertLevel level, uint32_t now_ms);

    /**
     * Advance the pattern. Returns true when the caller must apply `out_step`
     * to the hardware (step boundary reached), false otherwise.
     */
    bool tick(uint32_t now_ms, ToneStep& out_step);

    AlertLevel level() const { return level_; }
    const ToneStep& currentStep() const { return current_step_; }
    bool isSounding() const { return current_step_.freq_hz > 0; }
    /** Time spent in the current step, used to let a disc stop ringing. */
    uint32_t stepElapsedMs(uint32_t now_ms) const {
        return static_cast<uint32_t>(now_ms - step_started_ms_);
    }

private:
    AlertLevel level_ = AlertLevel::NONE;
    const ToneStep* steps_ = nullptr;
    std::size_t length_ = 0;
    std::size_t index_ = 0;
    uint32_t step_started_ms_ = 0;
    ToneStep current_step_;
};

}  // namespace rescuegrid
