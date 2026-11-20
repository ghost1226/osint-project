// vendors.h: Bluetooth SIG company ID -> name, and known tracker advertisement patterns.
#pragma once
#include <stddef.h>
#include <stdint.h>

// Name for a company ID, or nullptr when it isn't in the table.
const char* vendorName(uint16_t companyId);

// Number of entries in the vendor table (for tests).
size_t vendorCount();

enum class TrackerKind : uint8_t { None = 0, AppleFindMy, Tile, SamsungSmartTag };

const char* trackerName(TrackerKind kind);

// mfg:     raw manufacturer-specific data (first 2 bytes = company ID, little-endian), may be null.
// uuids16: 16-bit service UUIDs from the advertisement (service list and service data), may be null.
TrackerKind matchTracker(const uint8_t* mfg, size_t mfgLen, const uint16_t* uuids16, size_t uuidCount);
