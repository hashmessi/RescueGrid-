#include <unity.h>

#include <string>
#include <vector>

#include "../../firmware/src/incidents/duplicate_detector.h"

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

namespace {

Incident makeIncident(const std::string& id,
                      const std::string& area,
                      const std::string& landmark,
                      const std::string& category,
                      const std::string& status = "RECEIVED",
                      const std::string& parent_id = "") {
    Incident inc;
    inc.id = id;
    inc.location.area = area;
    inc.location.landmark = landmark;
    inc.category = category;
    inc.status = status;
    inc.parent_id = parent_id;
    return inc;
}

}  // namespace

void test_normalize_location_text(void) {
    TEST_ASSERT_EQUAL_STRING(
        "block a 2nd floor",
        DuplicateDetector::normalizeLocationText("  Block-A, 2nd  Floor! ").c_str()
    );
    TEST_ASSERT_EQUAL_STRING(
        "apt 12 wing b",
        DuplicateDetector::normalizeLocationText("Apt #12 / Wing-B.").c_str()
    );
    TEST_ASSERT_EQUAL_STRING(
        "",
        DuplicateDetector::normalizeLocationText("   ---,,,   ").c_str()
    );
    TEST_ASSERT_EQUAL_STRING(
        "",
        DuplicateDetector::normalizeLocationText("").c_str()
    );
}

void test_build_location_key(void) {
    IncidentLocation loc{"Block C,", "2nd-Floor!"};
    TEST_ASSERT_EQUAL_STRING("block c|2nd floor", DuplicateDetector::buildLocationKey(loc).c_str());

    IncidentLocation empty_landmark{"Sector 4", ""};
    TEST_ASSERT_EQUAL_STRING("sector 4|", DuplicateDetector::buildLocationKey(empty_landmark).c_str());
}

void test_same_location_same_category_flags_duplicate(void) {
    std::vector<Incident> existing = {
        makeIncident("INC-0001", "Block A", "2nd Floor", "TRAPPED", "RECEIVED")
    };
    Incident incoming = makeIncident("INC-0002", "  block-a ", "2nd floor!", "trapped");

    const DuplicateDetector::DuplicateCheckResult res =
        DuplicateDetector::detectDuplicate(incoming, existing);

    TEST_ASSERT_EQUAL_STRING("INC-0001", res.possible_duplicate_of.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(res.related_ids.size()));
}

void test_same_location_different_category_flags_related(void) {
    std::vector<Incident> existing = {
        makeIncident("INC-0001", "Block A", "2nd Floor", "TRAPPED", "ASSIGNED")
    };
    Incident incoming = makeIncident("INC-0002", "Block A", "2nd Floor", "MEDICAL");

    const DuplicateDetector::DuplicateCheckResult res =
        DuplicateDetector::detectDuplicate(incoming, existing);

    TEST_ASSERT_EQUAL_STRING("", res.possible_duplicate_of.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(res.related_ids.size()));
    TEST_ASSERT_EQUAL_STRING("INC-0001", res.related_ids[0].c_str());
}

void test_ignores_resolved_incidents(void) {
    std::vector<Incident> existing = {
        makeIncident("INC-0001", "Block A", "2nd Floor", "TRAPPED", "RESOLVED"),
        makeIncident("INC-0002", "Block A", "2nd Floor", "MEDICAL", "RESOLVED")
    };
    Incident incoming = makeIncident("INC-0003", "Block A", "2nd Floor", "TRAPPED");

    const DuplicateDetector::DuplicateCheckResult res =
        DuplicateDetector::detectDuplicate(incoming, existing);

    TEST_ASSERT_EQUAL_STRING("", res.possible_duplicate_of.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(res.related_ids.size()));
}

void test_ignores_self_id(void) {
    std::vector<Incident> existing = {
        makeIncident("INC-0001", "Block A", "2nd Floor", "TRAPPED", "RECEIVED")
    };
    Incident incoming = makeIncident("INC-0001", "Block A", "2nd Floor", "TRAPPED");

    const DuplicateDetector::DuplicateCheckResult res =
        DuplicateDetector::detectDuplicate(incoming, existing);

    TEST_ASSERT_EQUAL_STRING("", res.possible_duplicate_of.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(res.related_ids.size()));
}

void test_ignores_child_incidents_with_parent_id(void) {
    std::vector<Incident> existing = {
        makeIncident("INC-0001", "Block A", "2nd Floor", "TRAPPED", "RESOLVED", ""),
        makeIncident("INC-0002", "Block A", "2nd Floor", "TRAPPED", "RECEIVED", "INC-0001"),
        makeIncident("INC-0003", "Block A", "2nd Floor", "MEDICAL", "RECEIVED", "INC-0001")
    };
    Incident incoming = makeIncident("INC-0004", "Block A", "2nd Floor", "TRAPPED");

    const DuplicateDetector::DuplicateCheckResult res =
        DuplicateDetector::detectDuplicate(incoming, existing);

    TEST_ASSERT_EQUAL_STRING("", res.possible_duplicate_of.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(res.related_ids.size()));
}

void test_keeps_first_matching_active_parent(void) {
    std::vector<Incident> existing = {
        makeIncident("INC-0001", "Block A", "2nd Floor", "TRAPPED", "IN_PROGRESS", ""),
        makeIncident("INC-0002", "Block A", "2nd Floor", "TRAPPED", "RECEIVED", "")
    };
    Incident incoming = makeIncident("INC-0003", "Block A", "2nd Floor", "TRAPPED");

    const DuplicateDetector::DuplicateCheckResult res =
        DuplicateDetector::detectDuplicate(incoming, existing);

    TEST_ASSERT_EQUAL_STRING("INC-0001", res.possible_duplicate_of.c_str());
}

void test_empty_area_never_matches(void) {
    std::vector<Incident> existing = {
        makeIncident("INC-0001", "", "Gate 1", "TRAPPED", "RECEIVED"),
        makeIncident("INC-0002", "   ", "Gate 1", "MEDICAL", "RECEIVED")
    };
    Incident incoming = makeIncident("INC-0003", "!!!", "Gate 1", "TRAPPED");

    const DuplicateDetector::DuplicateCheckResult res =
        DuplicateDetector::detectDuplicate(incoming, existing);

    TEST_ASSERT_EQUAL_STRING("", res.possible_duplicate_of.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(res.related_ids.size()));
}

void test_different_landmark_does_not_match_and_related_deduplicated(void) {
    std::vector<Incident> existing = {
        makeIncident("INC-0001", "Block A", "3rd Floor", "TRAPPED", "RECEIVED"),
        makeIncident("INC-0002", "Block A", "2nd Floor", "MEDICAL", "RECEIVED"),
        makeIncident("INC-0002", "Block A", "2nd Floor", "MEDICAL", "RECEIVED"),
        makeIncident("INC-0003", "Block A", "2nd Floor", "FLOODED", "REVIEWED")
    };
    Incident incoming = makeIncident("INC-0004", "Block A", "2nd Floor", "TRAPPED");

    const DuplicateDetector::DuplicateCheckResult res =
        DuplicateDetector::detectDuplicate(incoming, existing);

    TEST_ASSERT_EQUAL_STRING("", res.possible_duplicate_of.c_str());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(res.related_ids.size()));
    TEST_ASSERT_EQUAL_STRING("INC-0002", res.related_ids[0].c_str());
    TEST_ASSERT_EQUAL_STRING("INC-0003", res.related_ids[1].c_str());
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_normalize_location_text);
    RUN_TEST(test_build_location_key);
    RUN_TEST(test_same_location_same_category_flags_duplicate);
    RUN_TEST(test_same_location_different_category_flags_related);
    RUN_TEST(test_ignores_resolved_incidents);
    RUN_TEST(test_ignores_self_id);
    RUN_TEST(test_ignores_child_incidents_with_parent_id);
    RUN_TEST(test_keeps_first_matching_active_parent);
    RUN_TEST(test_empty_area_never_matches);
    RUN_TEST(test_different_landmark_does_not_match_and_related_deduplicated);
    return UNITY_END();
}
