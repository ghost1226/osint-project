// vendors.cpp: company ID table and tracker pattern matching.
//
// Every name below is copied verbatim from the Bluetooth SIG Assigned Numbers list
// (assigned_numbers/company_identifiers/company_identifiers.yaml, downloaded 2026-11-20).
// Tracker identifiers were checked the same day:
//   Tile 0xFEED / 0xFEEC / 0xFD84 and Samsung 0xFD5A: SIG member_uuids.yaml.
//   Apple Find My offline finding: company 0x004C, type 0x12, length 0x19 (published research,
//   e.g. arXiv 2401.13584).
#include "vendors.h"

namespace {

struct Vendor {
    uint16_t id;
    const char* name;
};

// Sorted by ID so lookups can binary-search.
const Vendor kVendors[] = {
    {0x0002, "Intel Corp."},
    {0x0006, "Microsoft"},
    {0x000A, "Qualcomm Technologies International, Ltd. (QTIL)"},
    {0x000D, "Texas Instruments Inc."},
    {0x000F, "Broadcom Corporation"},
    {0x001D, "Qualcomm"},
    {0x0046, "MediaTek, Inc."},
    {0x004C, "Apple, Inc."},
    {0x0057, "Harman International Industries, Inc."},
    {0x0059, "Nordic Semiconductor ASA"},
    {0x005D, "Realtek Semiconductor Corporation"},
    {0x006B, "Polar Electro OY"},
    {0x0075, "Samsung Electronics Co. Ltd."},
    {0x0087, "Garmin International, Inc."},
    {0x009E, "Bose Corporation"},
    {0x00C4, "LG Electronics"},
    {0x00CC, "Beats Electronics"},
    {0x00CD, "Microchip Technology Inc."},
    {0x00E0, "Google"},
    {0x0103, "Bang & Olufsen A/S"},
    {0x012D, "Sony Corporation"},
    {0x0131, "Cypress Semiconductor"},
    {0x0157, "Anhui Huami Information Technology Co., Ltd."},
    {0x0171, "Amazon.com Services LLC"},
    {0x01AB, "Meta Platforms, Inc."},
    {0x01DA, "Logitech International SA"},
    {0x027D, "HUAWEI Technologies Co., Ltd."},
    {0x02E5, "Espressif Systems (Shanghai) Co., Ltd."},
    {0x02FF, "Silicon Laboratories"},
    {0x0304, "Oura Health Ltd"},
    {0x038F, "Xiaomi Inc."},
    {0x0499, "Ruuvi Innovations Ltd."},
    {0x058E, "Meta Platforms Technologies, LLC"},
    {0x05A7, "Sonos Inc"},
    {0x067C, "Tile, Inc."},
};

constexpr size_t kVendorCount = sizeof(kVendors) / sizeof(kVendors[0]);

constexpr uint16_t kAppleId = 0x004C;
constexpr uint8_t kFindMyType = 0x12;
constexpr uint8_t kFindMyLen = 0x19;

constexpr uint16_t kTileUuids[] = {0xFEED, 0xFEEC, 0xFD84};
constexpr uint16_t kSmartTagUuid = 0xFD5A;

}  // namespace

const char* vendorName(uint16_t companyId) {
    size_t lo = 0;
    size_t hi = kVendorCount;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (kVendors[mid].id == companyId) return kVendors[mid].name;
        if (kVendors[mid].id < companyId) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return nullptr;
}

size_t vendorCount() { return kVendorCount; }

const char* trackerName(TrackerKind kind) {
    switch (kind) {
        case TrackerKind::AppleFindMy: return "Apple Find My";
        case TrackerKind::Tile: return "Tile";
        case TrackerKind::SamsungSmartTag: return "Samsung SmartTag";
        case TrackerKind::None: break;
    }
    return "";
}

TrackerKind matchTracker(const uint8_t* mfg, size_t mfgLen, const uint16_t* uuids16, size_t uuidCount) {
    // Apple offline-finding payload: 4C 00 12 19 ...
    if (mfg != nullptr && mfgLen >= 4) {
        const uint16_t company = static_cast<uint16_t>(mfg[0] | (mfg[1] << 8));
        if (company == kAppleId && mfg[2] == kFindMyType && mfg[3] == kFindMyLen) {
            return TrackerKind::AppleFindMy;
        }
    }
    if (uuids16 != nullptr) {
        for (size_t i = 0; i < uuidCount; ++i) {
            for (uint16_t tile : kTileUuids) {
                if (uuids16[i] == tile) return TrackerKind::Tile;
            }
            if (uuids16[i] == kSmartTagUuid) return TrackerKind::SamsungSmartTag;
        }
    }
    return TrackerKind::None;
}
