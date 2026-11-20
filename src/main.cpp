// OSINT Project: passive ESP32 BLE device scanner.
// Listens only: no scan requests, no connections, no advertising. Authorized use only.
#include <Arduino.h>
#include <esp_random.h>

#include <algorithm>
#include <ctype.h>
#include <string.h>

#include "config.h"
#include "device_table.h"
#include "display.h"
#include "scanner.h"
#include "sdlog.h"
#include "vendors.h"

namespace {

DeviceTable gTable;
DeviceEntry gSnap[MAX_DEVICES];  // loop-side copy of the table (static: too big for the loop stack)

#if HASH_ADDRESSES
uint32_t gHashSeed = kFnvOffset;
#endif
bool gScanOk = false;
bool gOledOk = false;
bool gSdOk = false;

uint32_t gLastSummaryMs = 0;
uint32_t gLastOledMs = 0;
uint32_t gLastSdLogMs = 0;

char gLine[48];
size_t gLineLen = 0;

constexpr size_t kTypeCount = static_cast<size_t>(AddrType::Count);

// ------------------------------------------------------------------ helpers

void addrLabel(const DeviceEntry& e, char* out, size_t len) {
#if HASH_ADDRESSES
    snprintf(out, len, "h:%08lx", static_cast<unsigned long>(fnv1a32(e.addr, 6, gHashSeed)));
#else
    char mac[18];
    formatMac(e.addr, mac);
    snprintf(out, len, "%s", mac);
#endif
}

void vendorLabel(const DeviceEntry& e, char* out, size_t len) {
    if (!e.hasCompany) {
        snprintf(out, len, "%s", e.tracker != TrackerKind::None ? trackerName(e.tracker) : "-");
        return;
    }
    const char* name = vendorName(e.companyId);
    if (name != nullptr) {
        snprintf(out, len, "%s", name);
    } else {
        snprintf(out, len, "0x%04X", e.companyId);
    }
}

bool isPresent(const DeviceEntry& e, uint32_t now) { return now - e.lastSeenMs <= PRESENT_WINDOW_MS; }

size_t takeSnapshot() { return gTable.snapshot(gSnap, MAX_DEVICES); }

// ------------------------------------------------------------------ summary

struct VendorTally {
    bool hasCompany;
    uint16_t companyId;
    uint16_t count;
};

void printSummary(uint32_t now) {
    const size_t n = takeSnapshot();
    size_t present = 0;
    size_t byType[kTypeCount] = {};
    static VendorTally tallies[MAX_DEVICES];
    size_t tallyCount = 0;

    for (size_t i = 0; i < n; ++i) {
        const DeviceEntry& e = gSnap[i];
        if (!isPresent(e, now)) continue;
        present++;
        byType[static_cast<size_t>(e.type)]++;

        size_t t = 0;
        while (t < tallyCount && !(tallies[t].hasCompany == e.hasCompany && (!e.hasCompany || tallies[t].companyId == e.companyId))) {
            ++t;
        }
        if (t == tallyCount) tallies[tallyCount++] = VendorTally{e.hasCompany, e.companyId, 0};
        tallies[t].count++;
    }
    std::sort(tallies, tallies + tallyCount,
              [](const VendorTally& a, const VendorTally& b) { return a.count > b.count; });

    Serial.printf("\n[%6lu s] %u devices seen in the last %lu s (table %u/%u)\n", static_cast<unsigned long>(now / 1000),
                  static_cast<unsigned>(present), static_cast<unsigned long>(PRESENT_WINDOW_MS / 1000),
                  static_cast<unsigned>(n), static_cast<unsigned>(MAX_DEVICES));
    Serial.printf("  by type: public %u | random static %u | RPA %u | non-resolvable %u",
                  static_cast<unsigned>(byType[static_cast<size_t>(AddrType::Public)]),
                  static_cast<unsigned>(byType[static_cast<size_t>(AddrType::RandomStatic)]),
                  static_cast<unsigned>(byType[static_cast<size_t>(AddrType::ResolvablePrivate)]),
                  static_cast<unsigned>(byType[static_cast<size_t>(AddrType::NonResolvable)]));
    if (byType[static_cast<size_t>(AddrType::Reserved)] > 0) {
        Serial.printf(" | reserved %u", static_cast<unsigned>(byType[static_cast<size_t>(AddrType::Reserved)]));
    }
    Serial.println();

    Serial.print("  top vendors:");
    if (tallyCount == 0) Serial.print(" none");
    for (size_t t = 0; t < tallyCount && t < TOP_VENDORS; ++t) {
        char label[56];
        if (!tallies[t].hasCompany) {
            snprintf(label, sizeof(label), "(no company ID)");
        } else {
            const char* name = vendorName(tallies[t].companyId);
            if (name != nullptr) {
                snprintf(label, sizeof(label), "%s", name);
            } else {
                snprintf(label, sizeof(label), "0x%04X", tallies[t].companyId);
            }
        }
        Serial.printf("%s %s %u", t == 0 ? "" : " |", label, tallies[t].count);
    }
    Serial.println();
    Serial.println("  note: phones, watches and earbuds rotate random addresses, so these counts");
    Serial.println("        overstate the number of real devices. Treat them as an upper bound.");
}

// ------------------------------------------------------------------ tracker alert

void checkTrackers(uint32_t now) {
#if ENABLE_TRACKER_ALERT
    const size_t n = takeSnapshot();
    for (size_t i = 0; i < n; ++i) {
        const DeviceEntry& e = gSnap[i];
        if (e.tracker == TrackerKind::None || e.alerted || !isPresent(e, now)) continue;
        const uint32_t seenFor = e.lastSeenMs - e.firstSeenMs;
        if (seenFor <= TRACKER_ALERT_MS) continue;
        char addr[24];
        addrLabel(e, addr, sizeof(addr));
        Serial.printf("ALERT: %s tracker %s (%s) seen for %lu min, RSSI %d dBm (best %d)\n", trackerName(e.tracker),
                      addr, addrTypeName(e.type), static_cast<unsigned long>(seenFor / 60000), e.rssi, e.bestRssi);
        gTable.markAlerted(e.addr, e.bleAddrType);
    }
#else
    (void)now;
#endif
}

// ------------------------------------------------------------------ OLED + SD

void updateDisplay(uint32_t now) {
    if (!gOledOk) return;
    const size_t n = takeSnapshot();
    DisplayData d{};
    int strongest = -1;
    for (size_t i = 0; i < n; ++i) {
        const DeviceEntry& e = gSnap[i];
        if (!isPresent(e, now)) continue;
        d.present++;
        d.byType[static_cast<size_t>(e.type)]++;
        if (strongest < 0 || e.rssi > gSnap[strongest].rssi) strongest = static_cast<int>(i);
    }
    static char vendor[56];
    if (strongest >= 0) {
        vendorLabel(gSnap[strongest], vendor, sizeof(vendor));
        if (strcmp(vendor, "-") == 0) snprintf(vendor, sizeof(vendor), "unknown vendor");
        d.hasStrongest = true;
        d.strongestRssi = gSnap[strongest].rssi;
        d.strongestVendor = vendor;
    }
    display::show(d);
}

void logToSd(uint32_t now) {
    if (!gSdOk) return;
    const size_t n = takeSnapshot();
    for (size_t i = 0; i < n; ++i) {
        const DeviceEntry& e = gSnap[i];
        if (now - e.lastSeenMs > SD_LOG_INTERVAL_MS) continue;  // only devices heard in this tick
        char addr[24];
        char vendor[56];
        addrLabel(e, addr, sizeof(addr));
        if (e.hasCompany) {
            const char* name = vendorName(e.companyId);
            snprintf(vendor, sizeof(vendor), "%s", name != nullptr ? name : "");
        } else {
            vendor[0] = '\0';
        }
        sdlog::row(e.lastSeenMs, addr, addrTypeName(e.type), e.rssi, e.hasCompany, e.companyId, vendor, e.name);
    }
}

// ------------------------------------------------------------------ serial commands

void printHelp() {
    Serial.println("commands:");
    Serial.println("  list   all devices in the table, strongest signal first");
    Serial.println("  clear  empty the device table");
    Serial.println("  stats  scanner and memory counters");
    Serial.println("  help   this list");
}

void cmdList(uint32_t now) {
    const size_t n = takeSnapshot();
    std::sort(gSnap, gSnap + n, [](const DeviceEntry& a, const DeviceEntry& b) { return a.rssi > b.rssi; });
    Serial.printf("%u devices (strongest first)\n", static_cast<unsigned>(n));
    Serial.println("  #  address            type            rssi  best  hits   age_s  vendor                  name / tracker");
    for (size_t i = 0; i < n; ++i) {
        const DeviceEntry& e = gSnap[i];
        char addr[24];
        char vendor[56];
        addrLabel(e, addr, sizeof(addr));
        vendorLabel(e, vendor, sizeof(vendor));
        vendor[23] = '\0';  // keep the column width
        Serial.printf("%3u  %-17s  %-14s  %4d  %4d  %5lu  %6lu  %-23s %s%s%s\n", static_cast<unsigned>(i + 1), addr,
                      addrTypeName(e.type), e.rssi, e.bestRssi, static_cast<unsigned long>(e.hits),
                      static_cast<unsigned long>((now - e.lastSeenMs) / 1000), vendor, e.name,
                      (e.tracker != TrackerKind::None && e.name[0] != '\0') ? " " : "",
                      e.tracker != TrackerKind::None ? "[TRACKER]" : "");
    }
}

void cmdStats(uint32_t now) {
    const size_t n = takeSnapshot();
    size_t present = 0;
    for (size_t i = 0; i < n; ++i) {
        if (isPresent(gSnap[i], now)) present++;
    }
    const TableCounters c = gTable.counters();
    Serial.printf("uptime            %lu s\n", static_cast<unsigned long>(now / 1000));
    Serial.printf("scan              %s, passive, restarts %lu\n", gScanOk ? "running" : "FAILED TO START",
                  static_cast<unsigned long>(scanner::restarts()));
    Serial.printf("table             %u / %u entries, %u seen in last %lu s\n", static_cast<unsigned>(n),
                  static_cast<unsigned>(MAX_DEVICES), static_cast<unsigned>(present),
                  static_cast<unsigned long>(PRESENT_WINDOW_MS / 1000));
    Serial.printf("advertisements    %lu\n", static_cast<unsigned long>(c.advertisements));
    Serial.printf("pruned / evicted  %lu / %lu\n", static_cast<unsigned long>(c.pruned),
                  static_cast<unsigned long>(c.evictions));
    Serial.printf("free heap         %lu bytes (min %lu)\n", static_cast<unsigned long>(ESP.getFreeHeap()),
                  static_cast<unsigned long>(ESP.getMinFreeHeap()));
    Serial.printf("addresses         %s\n",
                  HASH_ADDRESSES ? (HASH_SALT_PER_BOOT ? "hashed, salted per boot" : "hashed, unsalted") : "raw MAC");
    Serial.printf("oled / sd         %s / %s%s\n", ENABLE_OLED ? (gOledOk ? "on" : "not found") : "off",
                  ENABLE_SD ? (gSdOk ? "logging to " : "no card") : "off", gSdOk ? sdlog::path() : "");
    Serial.printf("tracker alert     %s\n", ENABLE_TRACKER_ALERT ? "on" : "off");
}

void runCommand(char* cmd, uint32_t now) {
    // trim and lowercase
    while (*cmd == ' ' || *cmd == '\t') ++cmd;
    size_t len = strlen(cmd);
    while (len > 0 && (cmd[len - 1] == ' ' || cmd[len - 1] == '\t')) cmd[--len] = '\0';
    for (size_t i = 0; i < len; ++i) cmd[i] = static_cast<char>(tolower(static_cast<unsigned char>(cmd[i])));
    if (len == 0) return;

    if (strcmp(cmd, "list") == 0) {
        cmdList(now);
    } else if (strcmp(cmd, "clear") == 0) {
        gTable.clear();
        Serial.println("device table cleared");
    } else if (strcmp(cmd, "stats") == 0) {
        cmdStats(now);
    } else if (strcmp(cmd, "help") == 0) {
        printHelp();
    } else {
        Serial.printf("unknown command '%s' (type help)\n", cmd);
    }
}

void pollSerial(uint32_t now) {
    while (Serial.available() > 0) {
        const int c = Serial.read();
        if (c == '\n' || c == '\r') {
            gLine[gLineLen] = '\0';
            runCommand(gLine, now);
            gLineLen = 0;
        } else if (gLineLen < sizeof(gLine) - 1) {
            gLine[gLineLen++] = static_cast<char>(c);
        }
    }
}

}  // namespace

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(500);
    Serial.println();
    Serial.println("OSINT Project: passive BLE scanner (listen only). Authorized use only.");

#if HASH_ADDRESSES && HASH_SALT_PER_BOOT
    const uint32_t salt = esp_random();
    gHashSeed = fnv1a32(reinterpret_cast<const uint8_t*>(&salt), sizeof(salt));
#endif

    gOledOk = display::begin();
    gSdOk = sdlog::begin();
    gScanOk = scanner::begin(gTable);

    Serial.printf("scan %s | oled %s | sd %s%s\n", gScanOk ? "running" : "FAILED",
                  ENABLE_OLED ? (gOledOk ? "on" : "not found") : "off",
                  ENABLE_SD ? (gSdOk ? "logging to " : "no card") : "off", gSdOk ? sdlog::path() : "");
    printHelp();
}

void loop() {
    const uint32_t now = millis();
    pollSerial(now);

    if (now - gLastSummaryMs >= SUMMARY_INTERVAL_MS) {
        gLastSummaryMs = now;
        gTable.prune(now, STALE_MS);
        printSummary(now);
        checkTrackers(now);
    }
    if (ENABLE_OLED && now - gLastOledMs >= OLED_REFRESH_MS) {
        gLastOledMs = now;
        updateDisplay(now);
    }
    if (ENABLE_SD && now - gLastSdLogMs >= SD_LOG_INTERVAL_MS) {
        gLastSdLogMs = now;
        logToSd(now);
    }
    sdlog::tick(now);
    delay(10);
}
