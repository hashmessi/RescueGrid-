#include <unity.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../../firmware/src/incidents/priority_engine.h"

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

namespace {

bool containsSubstring(const std::vector<std::string>& items, const std::string& needle) {
    for (const auto& item : items) {
        if (item.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

Incident makeBaseIncident() {
    Incident inc;
    inc.id = "INC-0001";
    inc.location.area = "Block A";
    inc.location.landmark = "1st Floor";
    inc.category = "OTHER";
    inc.people_affected = 1;
    inc.immediate_danger = false;
    inc.confidence = "UNVERIFIED";
    inc.status = "RECEIVED";
    return inc;
}

}  // namespace

void test_p0_immediate_danger(void) {
    Incident inc = makeBaseIncident();
    inc.category = "FLOODED";
    inc.immediate_danger = true;

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P0", res.severity.c_str());
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "Immediate danger"));
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "Flooding"));
}

void test_p0_medical_category_case_insensitive(void) {
    Incident inc = makeBaseIncident();
    inc.category = " medical ";
    inc.immediate_danger = false;
    inc.people_affected = 1;

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P0", res.severity.c_str());
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "Medical emergency"));
}

void test_p0_trapped_with_vulnerability(void) {
    Incident inc = makeBaseIncident();
    inc.category = "TRAPPED";
    inc.vulnerability = {"ELDERLY"};

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P0", res.severity.c_str());
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "Trapped"));
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "ELDERLY"));
}

void test_p1_trapped_without_vulnerability(void) {
    Incident inc = makeBaseIncident();
    inc.category = "TRAPPED";
    inc.people_affected = 1;

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P1", res.severity.c_str());
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "Trapped"));
}

void test_p1_vulnerability_alone(void) {
    Incident inc = makeBaseIncident();
    inc.category = "SUPPLIES";
    inc.vulnerability = {"INFANT", "DISABLED"};

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P1", res.severity.c_str());
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "INFANT, DISABLED"));
}

void test_p1_four_or_more_people(void) {
    Incident inc = makeBaseIncident();
    inc.category = "OTHER";
    inc.people_affected = 4;

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P1", res.severity.c_str());
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "4 people affected"));
}

void test_p2_flooded_single_person(void) {
    Incident inc = makeBaseIncident();
    inc.category = "FLOODED";
    inc.people_affected = 1;

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P2", res.severity.c_str());
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "Flooding"));
}

void test_p2_two_to_three_people(void) {
    Incident inc2 = makeBaseIncident();
    inc2.people_affected = 2;
    const PriorityEngine::PriorityResult res2 = PriorityEngine::evaluatePriority(inc2);
    TEST_ASSERT_EQUAL_STRING("P2", res2.severity.c_str());
    TEST_ASSERT_TRUE(containsSubstring(res2.reasons, "2 people affected"));

    Incident inc3 = makeBaseIncident();
    inc3.people_affected = 3;
    const PriorityEngine::PriorityResult res3 = PriorityEngine::evaluatePriority(inc3);
    TEST_ASSERT_EQUAL_STRING("P2", res3.severity.c_str());
    TEST_ASSERT_TRUE(containsSubstring(res3.reasons, "3 people affected"));
}

void test_p3_standard_request_non_empty_reason(void) {
    Incident inc = makeBaseIncident();
    inc.category = "INFO";
    inc.people_affected = 1;

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P3", res.severity.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(res.reasons.size()));
    TEST_ASSERT_EQUAL_STRING("Standard support request", res.reasons[0].c_str());
}

void test_confidence_never_downgrades_or_promotes(void) {
    Incident p0_unverified = makeBaseIncident();
    p0_unverified.category = "MEDICAL";
    p0_unverified.confidence = "UNVERIFIED";
    TEST_ASSERT_EQUAL_STRING("P0", PriorityEngine::evaluatePriority(p0_unverified).severity.c_str());

    Incident p1_unverified = makeBaseIncident();
    p1_unverified.category = "TRAPPED";
    p1_unverified.confidence = "UNVERIFIED";
    TEST_ASSERT_EQUAL_STRING("P1", PriorityEngine::evaluatePriority(p1_unverified).severity.c_str());

    Incident p2_unverified = makeBaseIncident();
    p2_unverified.category = "FLOODED";
    p2_unverified.confidence = "UNVERIFIED";
    TEST_ASSERT_EQUAL_STRING("P2", PriorityEngine::evaluatePriority(p2_unverified).severity.c_str());

    Incident p3_verified = makeBaseIncident();
    p3_verified.category = "INFO";
    p3_verified.confidence = "VERIFIED";
    TEST_ASSERT_EQUAL_STRING("P3", PriorityEngine::evaluatePriority(p3_verified).severity.c_str());
}

void test_accumulates_all_matching_reasons(void) {
    Incident inc = makeBaseIncident();
    inc.immediate_danger = true;
    inc.category = "TRAPPED";
    inc.vulnerability = {"ELDERLY"};
    inc.people_affected = 5;

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P0", res.severity.c_str());
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(res.reasons.size()));
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "Immediate danger"));
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "Trapped"));
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "ELDERLY"));
    TEST_ASSERT_TRUE(containsSubstring(res.reasons, "5 people affected"));
}

void test_blank_vulnerability_strings_do_not_escalate(void) {
    Incident inc = makeBaseIncident();
    inc.category = "OTHER";
    inc.vulnerability = {"", "   "};
    inc.people_affected = 1;

    const PriorityEngine::PriorityResult res = PriorityEngine::evaluatePriority(inc);
    TEST_ASSERT_EQUAL_STRING("P3", res.severity.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(res.reasons.size()));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_p0_immediate_danger);
    RUN_TEST(test_p0_medical_category_case_insensitive);
    RUN_TEST(test_p0_trapped_with_vulnerability);
    RUN_TEST(test_p1_trapped_without_vulnerability);
    RUN_TEST(test_p1_vulnerability_alone);
    RUN_TEST(test_p1_four_or_more_people);
    RUN_TEST(test_p2_flooded_single_person);
    RUN_TEST(test_p2_two_to_three_people);
    RUN_TEST(test_p3_standard_request_non_empty_reason);
    RUN_TEST(test_confidence_never_downgrades_or_promotes);
    RUN_TEST(test_accumulates_all_matching_reasons);
    RUN_TEST(test_blank_vulnerability_strings_do_not_escalate);
    return UNITY_END();
}
