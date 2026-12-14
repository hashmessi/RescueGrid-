#pragma once

#include <cstdint>

#include "alert_pattern.h"

namespace rescuegrid {

/**
 * Hardware driver for the alert disc: an LEDC square wave over a bare piezo.
 *
 * The disc is used as an *output* only here. A bare disc driven at 50% duty is
 * a low-current load the ESP32 pin can source directly; an active/magnetic
 * buzzer drawing more than ~25 mA would need a transistor instead.
 */
class AlertBuzzer {
public:
    /** Attach the pin to an LEDC channel. Call once in setup(). */
    bool begin(uint8_t pin);

    /**
     * Drive the disc from the current incident state. Non-blocking: only the
     * LEDC peripheral is touched, and only on a pattern step boundary.
     * Returns true while the disc is actually being driven.
     */
    bool update(AlertLevel level, uint32_t now_ms);

    bool isSounding() const { return sequencer_.isSounding(); }
    AlertLevel level() const { return sequencer_.level(); }
    /**
     * How long the disc has been quiet. The listener uses this to wait out the
     * mechanical ring-down before trusting any sample as a knock.
     */
    uint32_t silenceElapsedMs(uint32_t now_ms) const {
        return sequencer_.isSounding() ? 0 : sequencer_.stepElapsedMs(now_ms);
    }
    void silence();

private:
    void apply(const ToneStep& step);

    uint8_t pin_ = 0;
    bool ready_ = false;
    uint16_t applied_freq_ = 0;
    AlertLevel last_level_ = AlertLevel::NONE;
    AlertSequencer sequencer_;
};

}  // namespace rescuegrid
