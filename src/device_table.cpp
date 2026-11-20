// device_table.cpp
#include "device_table.h"

#include <stdio.h>
#include <string.h>

const char* addrTypeName(AddrType type) {
    switch (type) {
        case AddrType::Public: return "public";
        case AddrType::RandomStatic: return "random static";
        case AddrType::ResolvablePrivate: return "RPA";
        case AddrType::NonResolvable: return "non-resolvable";
        case AddrType::Reserved: return "reserved";
        case AddrType::Count: break;
    }
    return "?";
}

AddrType classifyAddress(uint8_t bleAddrType, const uint8_t val[6]) {
    // 0 = public, 2 = public identity (resolved RPA). 1 = random, 3 = random static identity.
    if (bleAddrType == 0 || bleAddrType == 2) return AddrType::Public;
    if (bleAddrType == 3) return AddrType::RandomStatic;

    // NimBLE stores the address little-endian, so the MOST significant byte is val[5].
    // Same test NimBLE's own BLE_ADDR_IS_STATIC / _RPA / _NRPA macros use.
    switch (val[5] & 0xC0) {
        case 0xC0: return AddrType::RandomStatic;       // 11
        case 0x40: return AddrType::ResolvablePrivate;  // 01
        case 0x00: return AddrType::NonResolvable;      // 00
        default: return AddrType::Reserved;             // 10 (not valid for a random address)
    }
}

uint32_t fnv1a32(const uint8_t* data, size_t len, uint32_t seed) {
    uint32_t h = seed;
    for (size_t i = 0; i < len; ++i) {
        h ^= data[i];
        h *= 16777619u;
    }
    return h;
}

void formatMac(const uint8_t val[6], char out[18]) {
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X", val[5], val[4], val[3], val[2], val[1], val[0]);
}

DeviceTable::DeviceTable() : entries_{}, count_(0), counters_{} {
#ifdef ARDUINO
    mutex_ = xSemaphoreCreateMutex();
#endif
}

DeviceTable::~DeviceTable() {
#ifdef ARDUINO
    if (mutex_ != nullptr) vSemaphoreDelete(mutex_);
#endif
}

void DeviceTable::lock() const {
#ifdef ARDUINO
    xSemaphoreTake(mutex_, portMAX_DELAY);
#else
    mutex_.lock();
#endif
}

void DeviceTable::unlock() const {
#ifdef ARDUINO
    xSemaphoreGive(mutex_);
#else
    mutex_.unlock();
#endif
}

int DeviceTable::findLocked(const uint8_t addr[6], uint8_t bleAddrType) const {
    for (size_t i = 0; i < MAX_DEVICES; ++i) {
        const DeviceEntry& e = entries_[i];
        if (e.used && e.bleAddrType == bleAddrType && memcmp(e.addr, addr, 6) == 0) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void DeviceTable::record(const Observation& obs, uint32_t nowMs) {
    lock();
    counters_.advertisements++;

    int idx = findLocked(obs.addr, obs.bleAddrType);
    if (idx < 0) {
        // New device: take a free slot, or evict the entry seen longest ago.
        int freeSlot = -1;
        int oldest = -1;
        uint32_t oldestAge = 0;
        for (size_t i = 0; i < MAX_DEVICES; ++i) {
            if (!entries_[i].used) {
                freeSlot = static_cast<int>(i);
                break;
            }
            const uint32_t age = nowMs - entries_[i].lastSeenMs;
            if (oldest < 0 || age > oldestAge) {
                oldest = static_cast<int>(i);
                oldestAge = age;
            }
        }
        if (freeSlot >= 0) {
            idx = freeSlot;
            count_++;
        } else {
            idx = oldest;
            counters_.evictions++;
        }

        DeviceEntry& e = entries_[idx];
        e = DeviceEntry{};
        e.used = true;
        memcpy(e.addr, obs.addr, 6);
        e.bleAddrType = obs.bleAddrType;
        e.type = classifyAddress(obs.bleAddrType, obs.addr);
        e.bestRssi = obs.rssi;
        e.firstSeenMs = nowMs;
    }

    DeviceEntry& e = entries_[idx];
    e.rssi = obs.rssi;
    if (obs.rssi > e.bestRssi) e.bestRssi = obs.rssi;
    e.lastSeenMs = nowMs;
    e.hits++;
    if (obs.hasCompany) {
        e.hasCompany = true;
        e.companyId = obs.companyId;
    }
    if (obs.tracker != TrackerKind::None) e.tracker = obs.tracker;
    if (obs.name[0] != '\0') {
        strncpy(e.name, obs.name, DEVICE_NAME_LEN);
        e.name[DEVICE_NAME_LEN] = '\0';
    }
    unlock();
}

size_t DeviceTable::prune(uint32_t nowMs, uint32_t staleMs) {
    lock();
    size_t removed = 0;
    for (size_t i = 0; i < MAX_DEVICES; ++i) {
        DeviceEntry& e = entries_[i];
        if (e.used && nowMs - e.lastSeenMs > staleMs) {
            e = DeviceEntry{};
            removed++;
        }
    }
    count_ -= removed;
    counters_.pruned += removed;
    unlock();
    return removed;
}

void DeviceTable::clear() {
    lock();
    for (size_t i = 0; i < MAX_DEVICES; ++i) entries_[i] = DeviceEntry{};
    count_ = 0;
    unlock();
}

bool DeviceTable::markAlerted(const uint8_t addr[6], uint8_t bleAddrType) {
    lock();
    const int idx = findLocked(addr, bleAddrType);
    if (idx >= 0) entries_[idx].alerted = true;
    unlock();
    return idx >= 0;
}

size_t DeviceTable::snapshot(DeviceEntry* out, size_t maxOut) const {
    lock();
    size_t n = 0;
    for (size_t i = 0; i < MAX_DEVICES && n < maxOut; ++i) {
        if (entries_[i].used) out[n++] = entries_[i];
    }
    unlock();
    return n;
}

size_t DeviceTable::size() const {
    lock();
    const size_t n = count_;
    unlock();
    return n;
}

TableCounters DeviceTable::counters() const {
    lock();
    const TableCounters c = counters_;
    unlock();
    return c;
}
