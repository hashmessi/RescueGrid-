#pragma once

#include <cstdint>

namespace rescuegrid {

/**
 * Cadence-gated knock detector for a bare piezo disc.
 *
 * A single strike is meaningless (boxes get bumped), so this machine only
 * reports TRIGGER once `knocks_required` distinct strikes land inside
 * `burst_window_ms`. Every counted strike opens a `mask_window_ms` masking
 * window, because a struck disc keeps ringing well past the first peak and
 * without masking one knock would be counted several times.
 *
 * Pure C++ on purpose: no <Arduino.h>, so `pio test -e native` can drive the
 * whole state machine without ESP32 hardware.
 */
class PiezoDetector {
public:
    struct Config {
        int16_t knock_threshold = 900;    // ADC counts a strike must exceed
        uint32_t mask_window_ms = 60;     // after-ring suppression per strike
        uint32_t burst_window_ms = 2000;  // all strikes must land inside this
        uint8_t knocks_required = 3;      // strikes needed to accept a cadence
        uint32_t cooldown_ms = 60000;     // minimum gap between cadences
    };

    enum class Result : uint8_t {
        NONE,    // nothing of interest in this sample
        KNOCK,   // strike counted, cadence not complete yet
        TRIGGER  // cadence complete and outside the cooldown window
    };

    PiezoDetector();
    explicit PiezoDetector(const Config& config);

    /** Feed one raw ADC sample (12-bit, 0..4095) with its timestamp. */
    Result feed(int16_t sample, uint32_t now_ms);

    /**
     * Mute the input while the node's own buzzer is sounding, otherwise the
     * siren couples straight back into the disc and re-triggers itself.
     * Muting abandons a half-finished burst but keeps the cooldown state.
     */
    void setMuted(bool muted);
    bool isMuted() const { return muted_; }

    void reset();

    uint8_t knockCount() const { return knocks_; }
    const Config& config() const { return config_; }

private:
    void closeBurstIfStale(uint32_t now_ms);

    Config config_;
    bool muted_ = false;

    bool burst_active_ = false;
    uint32_t burst_started_ms_ = 0;
    bool has_last_strike_ = false;
    uint32_t last_strike_ms_ = 0;
    uint8_t knocks_ = 0;

    bool triggered_before_ = false;
    uint32_t last_trigger_ms_ = 0;
};

}  // namespace rescuegrid
