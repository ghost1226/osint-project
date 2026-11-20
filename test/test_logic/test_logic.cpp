// Host-side tests for the scanner's pure logic: `pio test -e native`.
#include <string.h>
#include <unity.h>

#include "device_table.h"
#include "vendors.h"

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------- address classes
// Written MSB-first as C0:11:22:33:44:55, stored by NimBLE little-endian.
static void test_random_static_reads_msb_from_val5() {
    const uint8_t val[6] = {0x55, 0x44, 0x33, 0x22, 0x11, 0xC0};
    TEST_ASSERT_EQUAL(static_cast<int>(AddrType::RandomStatic), static_cast<int>(classifyAddress(1, val)));
}

static void test_rpa() {
    const uint8_t val[6] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x7F};  // top bits 01
    TEST_ASSERT_EQUAL(static_cast<int>(AddrType::ResolvablePrivate), static_cast<int>(classifyAddress(1, val)));
}

static void test_non_resolvable() {
    const uint8_t val[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x3F};  // top bits 00
    TEST_ASSERT_EQUAL(static_cast<int>(AddrType::NonResolvable), static_cast<int>(classifyAddress(1, val)));
}

static void test_reserved_bits_10() {
    const uint8_t val[6] = {0, 0, 0, 0, 0, 0x80};
    TEST_ASSERT_EQUAL(static_cast<int>(AddrType::Reserved), static_cast<int>(classifyAddress(1, val)));
}

// The trap the spec warns about: a 0xC0 in the LEAST significant byte must not make it static.
static void test_byte_order_trap() {
    const uint8_t val[6] = {0xC0, 0, 0, 0, 0, 0x40};
    TEST_ASSERT_EQUAL(static_cast<int>(AddrType::ResolvablePrivate), static_cast<int>(classifyAddress(1, val)));
}

static void test_public_ignores_bits() {
    const uint8_t val[6] = {0, 0, 0, 0, 0, 0xC0};
    TEST_ASSERT_EQUAL(static_cast<int>(AddrType::Public), static_cast<int>(classifyAddress(0, val)));
    TEST_ASSERT_EQUAL(static_cast<int>(AddrType::Public), static_cast<int>(classifyAddress(2, val)));
    TEST_ASSERT_EQUAL(static_cast<int>(AddrType::RandomStatic), static_cast<int>(classifyAddress(3, val)));
}

static void test_format_mac_msb_first() {
    const uint8_t val[6] = {0x55, 0x44, 0x33, 0x22, 0x11, 0xC0};
    char out[18];
    formatMac(val, out);
    TEST_ASSERT_EQUAL_STRING("C0:11:22:33:44:55", out);
}

// ---------------------------------------------------------------- FNV-1a (published test vectors)
static void test_fnv1a_vectors() {
    TEST_ASSERT_EQUAL_HEX32(0x811C9DC5u, fnv1a32(nullptr, 0));
    TEST_ASSERT_EQUAL_HEX32(0xE40C292Cu, fnv1a32(reinterpret_cast<const uint8_t*>("a"), 1));
    TEST_ASSERT_EQUAL_HEX32(0xBF9CF968u, fnv1a32(reinterpret_cast<const uint8_t*>("foobar"), 6));
}

static void test_fnv1a_chaining_equals_one_pass() {
    const uint8_t* s = reinterpret_cast<const uint8_t*>("foobar");
    TEST_ASSERT_EQUAL_HEX32(fnv1a32(s, 6), fnv1a32(s + 3, 3, fnv1a32(s, 3)));
}

// ---------------------------------------------------------------- vendors
static void test_vendor_lookup() {
    TEST_ASSERT_EQUAL_STRING("Apple, Inc.", vendorName(0x004C));
    TEST_ASSERT_EQUAL_STRING("Microsoft", vendorName(0x0006));
    TEST_ASSERT_EQUAL_STRING("Google", vendorName(0x00E0));
    TEST_ASSERT_EQUAL_STRING("Samsung Electronics Co. Ltd.", vendorName(0x0075));
    TEST_ASSERT_EQUAL_STRING("Intel Corp.", vendorName(0x0002));    // first row
    TEST_ASSERT_EQUAL_STRING("Tile, Inc.", vendorName(0x067C));     // last row
    TEST_ASSERT_NULL(vendorName(0xFFFF));
    TEST_ASSERT_TRUE(vendorCount() >= 30);
}

// ---------------------------------------------------------------- trackers
static void test_tracker_find_my() {
    const uint8_t mfg[] = {0x4C, 0x00, 0x12, 0x19, 0x10, 0xAA};
    TEST_ASSERT_EQUAL(static_cast<int>(TrackerKind::AppleFindMy),
                      static_cast<int>(matchTracker(mfg, sizeof(mfg), nullptr, 0)));
}

static void test_tracker_apple_other_payload_is_not_find_my() {
    const uint8_t mfg[] = {0x4C, 0x00, 0x10, 0x05, 0x01};  // Apple "nearby" message
    TEST_ASSERT_EQUAL(static_cast<int>(TrackerKind::None), static_cast<int>(matchTracker(mfg, sizeof(mfg), nullptr, 0)));
}

static void test_tracker_short_mfg_is_safe() {
    const uint8_t mfg[] = {0x4C, 0x00, 0x12};
    TEST_ASSERT_EQUAL(static_cast<int>(TrackerKind::None), static_cast<int>(matchTracker(mfg, sizeof(mfg), nullptr, 0)));
}

static void test_tracker_uuids() {
    const uint16_t tile[] = {0x180F, 0xFEED};
    const uint16_t tileNew[] = {0xFD84};
    const uint16_t tag[] = {0xFD5A};
    const uint16_t none[] = {0x180F, 0x181A};
    TEST_ASSERT_EQUAL(static_cast<int>(TrackerKind::Tile), static_cast<int>(matchTracker(nullptr, 0, tile, 2)));
    TEST_ASSERT_EQUAL(static_cast<int>(TrackerKind::Tile), static_cast<int>(matchTracker(nullptr, 0, tileNew, 1)));
    TEST_ASSERT_EQUAL(static_cast<int>(TrackerKind::SamsungSmartTag), static_cast<int>(matchTracker(nullptr, 0, tag, 1)));
    TEST_ASSERT_EQUAL(static_cast<int>(TrackerKind::None), static_cast<int>(matchTracker(nullptr, 0, none, 2)));
}

// ---------------------------------------------------------------- device table
static DeviceTable table;  // ~10 KB: static, not on the stack

static Observation makeObs(uint8_t lsb, int8_t rssi, uint8_t bleType = 0) {
    Observation o{};
    o.addr[0] = lsb;
    o.addr[5] = 0xC0;
    o.bleAddrType = bleType;
    o.rssi = rssi;
    return o;
}

static void test_table_record_and_update() {
    table.clear();
    table.record(makeObs(1, -80), 1000);
    table.record(makeObs(1, -60), 2000);
    table.record(makeObs(1, -70), 3000);
    TEST_ASSERT_EQUAL_UINT32(1, table.size());

    static DeviceEntry snap[MAX_DEVICES];
    TEST_ASSERT_EQUAL_UINT32(1, table.snapshot(snap, MAX_DEVICES));
    TEST_ASSERT_EQUAL_INT8(-70, snap[0].rssi);
    TEST_ASSERT_EQUAL_INT8(-60, snap[0].bestRssi);
    TEST_ASSERT_EQUAL_UINT32(1000, snap[0].firstSeenMs);
    TEST_ASSERT_EQUAL_UINT32(3000, snap[0].lastSeenMs);
    TEST_ASSERT_EQUAL_UINT32(3, snap[0].hits);
}

static void test_table_same_bytes_different_type_are_separate() {
    table.clear();
    table.record(makeObs(1, -50, 0), 0);
    table.record(makeObs(1, -50, 1), 0);
    TEST_ASSERT_EQUAL_UINT32(2, table.size());
}

static void test_table_keeps_company_and_name() {
    table.clear();
    Observation o = makeObs(2, -55);
    o.hasCompany = true;
    o.companyId = 0x004C;
    strcpy(o.name, "Phone");
    table.record(o, 0);
    table.record(makeObs(2, -56), 10);  // later packet without name/company keeps the old ones
    static DeviceEntry snap[MAX_DEVICES];
    table.snapshot(snap, MAX_DEVICES);
    TEST_ASSERT_TRUE(snap[0].hasCompany);
    TEST_ASSERT_EQUAL_HEX16(0x004C, snap[0].companyId);
    TEST_ASSERT_EQUAL_STRING("Phone", snap[0].name);
}

static void test_table_prune() {
    table.clear();
    table.record(makeObs(1, -50), 0);
    table.record(makeObs(2, -50), 290000);
    TEST_ASSERT_EQUAL_UINT32(1, table.prune(301000, 300000));
    TEST_ASSERT_EQUAL_UINT32(1, table.size());
}

static void test_table_evicts_oldest_when_full() {
    table.clear();
    for (size_t i = 0; i < MAX_DEVICES; ++i) {
        Observation o = makeObs(static_cast<uint8_t>(i), -50);
        o.addr[1] = static_cast<uint8_t>(i >> 8);
        table.record(o, 1000 + static_cast<uint32_t>(i));  // device 0 is the oldest
    }
    TEST_ASSERT_EQUAL_UINT32(MAX_DEVICES, table.size());
    Observation fresh = makeObs(0xEE, -40);
    fresh.addr[1] = 0xEE;
    table.record(fresh, 99999);
    TEST_ASSERT_EQUAL_UINT32(MAX_DEVICES, table.size());
    TEST_ASSERT_EQUAL_UINT32(1, table.counters().evictions);
    static DeviceEntry snap[MAX_DEVICES];
    const size_t n = table.snapshot(snap, MAX_DEVICES);
    bool oldestGone = true;
    for (size_t i = 0; i < n; ++i) {
        if (snap[i].addr[0] == 0 && snap[i].addr[1] == 0) oldestGone = false;
    }
    TEST_ASSERT_TRUE(oldestGone);
}

static void test_table_mark_alerted_and_clear() {
    table.clear();
    Observation o = makeObs(9, -50);
    table.record(o, 0);
    TEST_ASSERT_TRUE(table.markAlerted(o.addr, o.bleAddrType));
    static DeviceEntry snap[MAX_DEVICES];
    table.snapshot(snap, MAX_DEVICES);
    TEST_ASSERT_TRUE(snap[0].alerted);
    table.clear();
    TEST_ASSERT_EQUAL_UINT32(0, table.size());
    TEST_ASSERT_FALSE(table.markAlerted(o.addr, o.bleAddrType));
}

// Timestamps wrap after ~49.7 days of uptime; ages must still come out right.
static void test_table_prune_across_millis_wrap() {
    table.clear();
    table.record(makeObs(1, -50), 0xFFFFFF00u);
    TEST_ASSERT_EQUAL_UINT32(0, table.prune(0x00000100u, 300000));  // only 512 ms later
    TEST_ASSERT_EQUAL_UINT32(1, table.size());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_random_static_reads_msb_from_val5);
    RUN_TEST(test_rpa);
    RUN_TEST(test_non_resolvable);
    RUN_TEST(test_reserved_bits_10);
    RUN_TEST(test_byte_order_trap);
    RUN_TEST(test_public_ignores_bits);
    RUN_TEST(test_format_mac_msb_first);
    RUN_TEST(test_fnv1a_vectors);
    RUN_TEST(test_fnv1a_chaining_equals_one_pass);
    RUN_TEST(test_vendor_lookup);
    RUN_TEST(test_tracker_find_my);
    RUN_TEST(test_tracker_apple_other_payload_is_not_find_my);
    RUN_TEST(test_tracker_short_mfg_is_safe);
    RUN_TEST(test_tracker_uuids);
    RUN_TEST(test_table_record_and_update);
    RUN_TEST(test_table_same_bytes_different_type_are_separate);
    RUN_TEST(test_table_keeps_company_and_name);
    RUN_TEST(test_table_prune);
    RUN_TEST(test_table_evicts_oldest_when_full);
    RUN_TEST(test_table_mark_alerted_and_clear);
    RUN_TEST(test_table_prune_across_millis_wrap);
    return UNITY_END();
}
