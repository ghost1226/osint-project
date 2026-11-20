// sdlog.h: optional microSD CSV log (ENABLE_SD). A new file per boot, flushed every SD_FLUSH_MS.
// Columns: timestamp_ms,addr_or_hash,type,rssi,company_id,vendor,name
#pragma once
#include <stdint.h>

#include "config.h"

#if ENABLE_SD
namespace sdlog {
bool begin();                 // mounts the card and opens /scan_NNNN.csv
const char* path();           // current file, or "" if not logging
void row(uint32_t timestampMs, const char* addr, const char* type, int rssi, bool hasCompany, uint16_t companyId,
         const char* vendor, const char* name);
void tick(uint32_t nowMs);    // flushes when SD_FLUSH_MS has passed
}  // namespace sdlog
#else
namespace sdlog {
inline bool begin() { return false; }
inline const char* path() { return ""; }
inline void row(uint32_t, const char*, const char*, int, bool, uint16_t, const char*, const char*) {}
inline void tick(uint32_t) {}
}  // namespace sdlog
#endif
