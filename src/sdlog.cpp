// sdlog.cpp: CSV logging to microSD, compiled only when ENABLE_SD is 1.
#include "sdlog.h"

#if ENABLE_SD
#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <SPI.h>

namespace sdlog {
namespace {

File gFile;
char gPath[24] = "";
uint32_t gLastFlushMs = 0;

// Writes a CSV field, quoting it when it holds a comma, quote or newline.
void writeField(const char* s) {
    if (strpbrk(s, ",\"\r\n") == nullptr) {
        gFile.print(s);
        return;
    }
    gFile.print('"');
    for (const char* p = s; *p != '\0'; ++p) {
        if (*p == '"') gFile.print('"');
        gFile.print(*p);
    }
    gFile.print('"');
}

}  // namespace

bool begin() {
    SPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
    if (!SD.begin(SD_CS_PIN, SPI)) return false;

    // New file per boot: first unused /scan_0001.csv ... /scan_9999.csv
    for (int i = 1; i <= 9999; ++i) {
        snprintf(gPath, sizeof(gPath), "/scan_%04d.csv", i);
        if (!SD.exists(gPath)) {
            gFile = SD.open(gPath, FILE_WRITE);
            break;
        }
    }
    if (!gFile) {
        gPath[0] = '\0';
        return false;
    }
    gFile.println("timestamp_ms,addr_or_hash,type,rssi,company_id,vendor,name");
    gFile.flush();
    gLastFlushMs = millis();
    return true;
}

const char* path() { return gPath; }

void row(uint32_t timestampMs, const char* addr, const char* type, int rssi, bool hasCompany, uint16_t companyId,
         const char* vendor, const char* name) {
    if (!gFile) return;
    char buf[48];
    snprintf(buf, sizeof(buf), "%lu,", static_cast<unsigned long>(timestampMs));
    gFile.print(buf);
    writeField(addr);
    gFile.print(',');
    writeField(type);
    snprintf(buf, sizeof(buf), ",%d,", rssi);
    gFile.print(buf);
    if (hasCompany) {
        snprintf(buf, sizeof(buf), "0x%04X", companyId);
        gFile.print(buf);
    }
    gFile.print(',');
    writeField(vendor);
    gFile.print(',');
    writeField(name);
    gFile.print('\n');
}

void tick(uint32_t nowMs) {
    if (gFile && nowMs - gLastFlushMs >= SD_FLUSH_MS) {
        gFile.flush();
        gLastFlushMs = nowMs;
    }
}

}  // namespace sdlog
#endif  // ENABLE_SD
