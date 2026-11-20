// display.h: optional SSD1306 128x64 status screen (ENABLE_OLED).
// With the flag off, every function is an empty inline and the OLED library isn't compiled.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "device_table.h"

struct DisplayData {
    size_t present;                                   // devices seen in the last 60 s
    size_t byType[static_cast<size_t>(AddrType::Count)];
    bool hasStrongest;
    int8_t strongestRssi;
    const char* strongestVendor;                      // never null when hasStrongest
};

#if ENABLE_OLED
namespace display {
bool begin();
void show(const DisplayData& data);
}  // namespace display
#else
namespace display {
inline bool begin() { return false; }
inline void show(const DisplayData&) {}
}  // namespace display
#endif
