#include <unity.h>

#include <cstdint>

#include "../../firmware/src/alerts/alert_pattern.h"
#include "../../firmware/src/incidents/piezo_detector.h"

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

namespace {

using rescuegrid::AlertLevel;
using rescuegrid::AlertSequencer;
using rescuegrid::PiezoDetector;
using rescuegrid::ToneStep;

constexpr int16_t kStrike = 3500;  // well above the 900-count threshold
constexpr int16_t kQuiet = 10;     // disc at rest

PiezoDetector::Config defaultConfig() {
    PiezoDetector::Config cfg;  // 900 / 60 ms / 2000 ms / 3 knocks / 60 s
    return cfg;
}

/** Three clean strikes 100 ms apart, i.e. a deliberate knock cadence. */
PiezoDetector::Result feedCadence(PiezoDetector& detector, uint32_t start_ms) {
    PiezoDetector::Result result = detector.feed(kStrike, start_ms);
    result = detector.feed(kStrike, start_ms + 100);
    result = detector.feed(kStrike, start_ms + 200);
    return result;
}

void test_single_strike_never_triggers(void) {
    PiezoDetector detector(defaultConfig());

    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 0)));
    // Nothing else happens: one bump is not a survivor.
    for (uint32_t t = 100; t < 5000; t += 100) {
        TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::NONE),
                          static_cast<int>(detector.feed(kQuiet, t)));
    }
    TEST_ASSERT_EQUAL_UINT8(0, detector.knockCount());
}

void test_ring_down_inside_mask_window_counts_once(void) {
    PiezoDetector detector(defaultConfig());

    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 0)));
    // A struck disc keeps ringing: 59 ms of sustained peaks is one knock.
    for (uint32_t t = 2; t < 60; t += 2) {
        TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::NONE),
                          static_cast<int>(detector.feed(kStrike, t)));
    }
    TEST_ASSERT_EQUAL_UINT8(1, detector.knockCount());
}

void test_cadence_triggers_once(void) {
    PiezoDetector detector(defaultConfig());

    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 100)));
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::TRIGGER),
                      static_cast<int>(detector.feed(kStrike, 200)));
    TEST_ASSERT_EQUAL_UINT8(0, detector.knockCount());
}

void test_strikes_outside_burst_window_do_not_accumulate(void) {
    PiezoDetector detector(defaultConfig());

    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 1800)));

    // 2500 ms is past the 2000 ms burst window: the earlier knock expires and
    // this strike starts a fresh burst instead of completing the old one.
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 2500)));
    TEST_ASSERT_EQUAL_UINT8(1, detector.knockCount());
}

void test_cooldown_suppresses_a_second_cadence(void) {
    PiezoDetector detector(defaultConfig());

    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::TRIGGER),
                      static_cast<int>(feedCadence(detector, 0)));

    // Same cadence 600 ms later: the survivor is still knocking, but the store
    // must not receive another incident (MAX_INCIDENTS is only 60).
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::NONE),
                      static_cast<int>(feedCadence(detector, 600)));

    // Past the 60 s cooldown a real second cadence is accepted again.
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::TRIGGER),
                      static_cast<int>(feedCadence(detector, 61000)));
}

void test_mute_abandons_partial_burst_and_restarts_after(void) {
    PiezoDetector detector(defaultConfig());

    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 100)));
    TEST_ASSERT_EQUAL_UINT8(2, detector.knockCount());

    detector.setMuted(true);
    TEST_ASSERT_TRUE(detector.isMuted());
    // While the node's own siren plays, the disc hears the siren, not a knock.
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::NONE),
                      static_cast<int>(detector.feed(kStrike, 200)));

    detector.setMuted(false);
    TEST_ASSERT_FALSE(detector.isMuted());
    TEST_ASSERT_EQUAL_UINT8(0, detector.knockCount());
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(kStrike, 300)));
}

void test_sub_threshold_samples_never_count(void) {
    PiezoDetector detector(defaultConfig());

    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::NONE),
                      static_cast<int>(detector.feed(899, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::KNOCK),
                      static_cast<int>(detector.feed(900, 200)));

    // Bipolar disc output clips negative; it must not wrap into a huge peak.
    TEST_ASSERT_EQUAL(static_cast<int>(PiezoDetector::Result::NONE),
                      static_cast<int>(detector.feed(-4000, 400)));
}

void test_missing_none_pattern_is_silent(void) {
    std::size_t length = 123;
    TEST_ASSERT_NULL(rescuegrid::AlertPattern::patternFor(AlertLevel::NONE, length));
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(length));

    TEST_ASSERT_NOT_NULL(rescuegrid::AlertPattern::patternFor(AlertLevel::CRITICAL, length));
    TEST_ASSERT_TRUE(length > 0);
}

void test_sequencer_emits_first_step_immediately(void) {
    AlertSequencer sequencer;
    sequencer.select(AlertLevel::CRITICAL, 0);

    TEST_ASSERT_TRUE(sequencer.isSounding());
    TEST_ASSERT_EQUAL_UINT16(2200, sequencer.currentStep().freq_hz);
    TEST_ASSERT_EQUAL_UINT16(170, sequencer.currentStep().duration_ms);

    ToneStep step;
    TEST_ASSERT_FALSE(sequencer.tick(169, step));
    TEST_ASSERT_TRUE(sequencer.tick(170, step));
    TEST_ASSERT_EQUAL_UINT16(0, step.freq_hz);  // silence gap
    TEST_ASSERT_FALSE(sequencer.isSounding());
}

void test_sequencer_loops_the_pattern(void) {
    AlertSequencer sequencer;
    sequencer.select(AlertLevel::ATTENTION, 0);

    std::size_t length = 0;
    rescuegrid::AlertPattern::patternFor(AlertLevel::ATTENTION, length);

    ToneStep step;
    uint32_t now = 0;
    for (std::size_t i = 0; i < length; ++i) {
        now += sequencer.currentStep().duration_ms;
        TEST_ASSERT_TRUE(sequencer.tick(now, step));
    }
    // After one full lap we are back on the opening chime.
    TEST_ASSERT_EQUAL_UINT16(1750, step.freq_hz);
}

void test_sequencer_restarts_when_level_changes(void) {
    AlertSequencer sequencer;
    sequencer.select(AlertLevel::CRITICAL, 0);

    ToneStep step;
    TEST_ASSERT_TRUE(sequencer.tick(170, step));
    TEST_ASSERT_EQUAL_UINT16(0, step.freq_hz);

    sequencer.select(AlertLevel::ATTENTION, 200);
    TEST_ASSERT_EQUAL(static_cast<int>(AlertLevel::ATTENTION),
                      static_cast<int>(sequencer.level()));
    TEST_ASSERT_EQUAL_UINT16(1750, sequencer.currentStep().freq_hz);
}

void test_sequencer_survives_a_long_stall(void) {
    AlertSequencer sequencer;
    sequencer.select(AlertLevel::CRITICAL, 0);

    ToneStep step;
    // A 5 s stall (flash write, GC) must advance one step, not stampede.
    TEST_ASSERT_TRUE(sequencer.tick(5000, step));
    TEST_ASSERT_FALSE(sequencer.tick(5001, step));
    TEST_ASSERT_TRUE(sequencer.tick(5000 + step.duration_ms, step));
}

void test_sequencer_silent_level_reports_no_sound(void) {
    AlertSequencer sequencer;
    sequencer.select(AlertLevel::CRITICAL, 0);
    TEST_ASSERT_TRUE(sequencer.isSounding());

    sequencer.select(AlertLevel::NONE, 0);
    TEST_ASSERT_FALSE(sequencer.isSounding());

    ToneStep step;
    TEST_ASSERT_FALSE(sequencer.tick(100000, step));
}

}  // namespace

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_single_strike_never_triggers);
    RUN_TEST(test_ring_down_inside_mask_window_counts_once);
    RUN_TEST(test_cadence_triggers_once);
    RUN_TEST(test_strikes_outside_burst_window_do_not_accumulate);
    RUN_TEST(test_cooldown_suppresses_a_second_cadence);
    RUN_TEST(test_mute_abandons_partial_burst_and_restarts_after);
    RUN_TEST(test_sub_threshold_samples_never_count);
    RUN_TEST(test_missing_none_pattern_is_silent);
    RUN_TEST(test_sequencer_emits_first_step_immediately);
    RUN_TEST(test_sequencer_loops_the_pattern);
    RUN_TEST(test_sequencer_restarts_when_level_changes);
    RUN_TEST(test_sequencer_survives_a_long_stall);
    RUN_TEST(test_sequencer_silent_level_reports_no_sound);
    return UNITY_END();
}
