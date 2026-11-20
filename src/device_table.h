// device_table.h: fixed-size, mutex-protected table of BLE devices seen, keyed by address.
//
// Writers: the NimBLE host task (record()). Readers: the Arduino loop (snapshot() etc.).
// Every public method takes the lock, so callers never touch the table directly.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "vendors.h"

#ifdef ARDUINO
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#else
#include <mutex>
#endif

// BLE address classes. Random addresses are split by the top two bits of the most
// significant byte (Core Spec Vol 6 Part B 1.3).
enum class AddrType : uint8_t { Public = 0, RandomStatic, ResolvablePrivate, NonResolvable, Reserved, Count };

const char* addrTypeName(AddrType type);

// bleAddrType: 0 = public, 1 = random (NimBLE / HCI values; 2 and 3 are the "identity" forms
// reported after resolution and are treated as public / random static).
// val: the 6 address bytes in NimBLE order, which is LITTLE-endian: val[5] is the most significant byte.
AddrType classifyAddress(uint8_t bleAddrType, const uint8_t val[6]);

// 32-bit FNV-1a. Continue a running hash by passing the previous result as `seed`.
constexpr uint32_t kFnvOffset = 2166136261u;
uint32_t fnv1a32(const uint8_t* data, size_t len, uint32_t seed = kFnvOffset);

// "AA:BB:CC:DD:EE:FF", most significant byte first (how addresses are normally written).
void formatMac(const uint8_t val[6], char out[18]);

// One advertisement, already copied out of NimBLE's object on the BLE task.
struct Observation {
    uint8_t addr[6];
    uint8_t bleAddrType;
    int8_t rssi;
    bool hasCompany;
    uint16_t companyId;
    TrackerKind tracker;
    char name[DEVICE_NAME_LEN + 1];
};

struct DeviceEntry {
    bool used;
    uint8_t addr[6];
    uint8_t bleAddrType;
    AddrType type;
    int8_t rssi;
    int8_t bestRssi;
    uint32_t firstSeenMs;
    uint32_t lastSeenMs;
    uint32_t hits;
    bool hasCompany;
    uint16_t companyId;
    TrackerKind tracker;
    bool alerted;
    char name[DEVICE_NAME_LEN + 1];
};

struct TableCounters {
    uint32_t advertisements;  // record() calls
    uint32_t evictions;       // entries pushed out because the table was full
    uint32_t pruned;          // entries removed for being stale
};

class DeviceTable {
  public:
    DeviceTable();
    ~DeviceTable();
    DeviceTable(const DeviceTable&) = delete;
    DeviceTable& operator=(const DeviceTable&) = delete;

    void record(const Observation& obs, uint32_t nowMs);
    size_t prune(uint32_t nowMs, uint32_t staleMs);
    void clear();
    bool markAlerted(const uint8_t addr[6], uint8_t bleAddrType);

    // Copies the used entries into `out` (at most `maxOut`) and returns how many were copied.
    size_t snapshot(DeviceEntry* out, size_t maxOut) const;
    size_t size() const;
    TableCounters counters() const;

    static constexpr size_t capacity() { return MAX_DEVICES; }

  private:
    void lock() const;
    void unlock() const;
    int findLocked(const uint8_t addr[6], uint8_t bleAddrType) const;

    DeviceEntry entries_[MAX_DEVICES];
    size_t count_;
    TableCounters counters_;
#ifdef ARDUINO
    SemaphoreHandle_t mutex_;
#else
    mutable std::mutex mutex_;
#endif
};
