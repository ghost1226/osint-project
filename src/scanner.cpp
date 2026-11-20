// scanner.cpp: passive scan only. The ESP32 never sends a scan request,
// never connects, and never advertises.
#include "scanner.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <string.h>

#include "config.h"
#include "vendors.h"

namespace scanner {
namespace {

DeviceTable* gTable = nullptr;
volatile uint32_t gRestarts = 0;

constexpr size_t kMaxUuids = 8;

void copyName(const std::string& src, char* dst) {
    size_t n = 0;
    for (char c : src) {
        if (n >= DEVICE_NAME_LEN) break;
        // Printable ASCII only; commas and quotes are handled when the CSV is written.
        dst[n++] = (c >= 0x20 && c < 0x7F) ? c : '?';
    }
    dst[n] = '\0';
}

void addUuid16(const NimBLEUUID& uuid, uint16_t* out, size_t& count) {
    if (count >= kMaxUuids || uuid.bitSize() != 16) return;
    out[count++] = reinterpret_cast<const ble_uuid16_t*>(uuid.getBase())->value;
}

class Callbacks : public NimBLEScanCallbacks {
    // Runs on the NimBLE host task: copy what's needed, update the table, return quickly.
    void onResult(const NimBLEAdvertisedDevice* dev) override {
        if (gTable == nullptr) return;

        Observation obs{};
        const NimBLEAddress& addr = dev->getAddress();
        memcpy(obs.addr, addr.getVal(), 6);
        obs.bleAddrType = addr.getType();
        obs.rssi = dev->getRSSI();

        std::string mfg;
        if (dev->haveManufacturerData()) {
            mfg = dev->getManufacturerData();
            if (mfg.size() >= 2) {
                obs.hasCompany = true;
                obs.companyId = static_cast<uint16_t>(static_cast<uint8_t>(mfg[0]) |
                                                      (static_cast<uint8_t>(mfg[1]) << 8));
            }
        }

        uint16_t uuids[kMaxUuids];
        size_t uuidCount = 0;
        const uint8_t svcCount = dev->getServiceUUIDCount();
        for (uint8_t i = 0; i < svcCount; ++i) addUuid16(dev->getServiceUUID(i), uuids, uuidCount);
        const uint8_t dataCount = dev->getServiceDataCount();
        for (uint8_t i = 0; i < dataCount; ++i) addUuid16(dev->getServiceDataUUID(i), uuids, uuidCount);

        obs.tracker = matchTracker(reinterpret_cast<const uint8_t*>(mfg.data()), mfg.size(), uuids, uuidCount);

        if (dev->haveName()) copyName(dev->getName(), obs.name);

        gTable->record(obs, millis());
    }

    void onScanEnd(const NimBLEScanResults& /*results*/, int /*reason*/) override {
        gRestarts = gRestarts + 1;
        NimBLEDevice::getScan()->start(SCAN_DURATION_MS, false, true);
    }
};

Callbacks gCallbacks;

}  // namespace

bool begin(DeviceTable& table) {
    gTable = &table;
    NimBLEDevice::init("");

    NimBLEScan* scan = NimBLEDevice::getScan();
    scan->setScanCallbacks(&gCallbacks, true);  // true = report duplicates so RSSI stays fresh
    scan->setActiveScan(false);                 // passive: never send scan requests
    scan->setInterval(SCAN_INTERVAL_MS);
    scan->setWindow(SCAN_WINDOW_MS);
    scan->setMaxResults(0);                     // keep nothing in NimBLE; the device table is the store
    return scan->start(SCAN_DURATION_MS, false, true);
}

uint32_t restarts() { return gRestarts; }

}  // namespace scanner
