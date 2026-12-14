#include "alert_buzzer.h"

#include <Arduino.h>

namespace rescuegrid {
namespace {
// Highest tone in the patterns is 2.9 kHz; 10-bit resolution keeps the timers
// well inside the LEDC frequency/duty limits across the whole range.
constexpr uint32_t kLedcResolutionBits = 10;
constexpr uint32_t kAttachFrequencyHz = 2700;
}  // namespace

bool AlertBuzzer::begin(uint8_t pin) {
    pin_ = pin;
    ready_ = ledcAttach(pin_, kAttachFrequencyHz, kLedcResolutionBits);
    if (!ready_) {
        return false;
    }
    applied_freq_ = 0;
    ledcWriteTone(pin_, 0);  // start silent
    return true;
}

void AlertBuzzer::apply(const ToneStep& step) {
    if (!ready_) {
        return;
    }
    if (step.freq_hz == applied_freq_) {
        return;
    }
    applied_freq_ = step.freq_hz;
    // Core 3.x: ledcWriteTone sets the frequency and drives 50% duty; a
    // frequency of 0 silences the channel.
    ledcWriteTone(pin_, step.freq_hz);
}

bool AlertBuzzer::update(AlertLevel level, uint32_t now_ms) {
    if (!ready_) {
        return false;
    }

    const bool level_changed = (level != last_level_);
    last_level_ = level;
    sequencer_.select(level, now_ms);

    if (level_changed) {
        apply(sequencer_.currentStep());
    }

    ToneStep step;
    if (sequencer_.tick(now_ms, step)) {
        apply(step);
    }

    return sequencer_.isSounding();
}

void AlertBuzzer::silence() {
    sequencer_.select(AlertLevel::NONE, 0);
    last_level_ = AlertLevel::NONE;
    if (ready_) {
        applied_freq_ = 0;
        ledcWriteTone(pin_, 0);
    }
}

}  // namespace rescuegrid
