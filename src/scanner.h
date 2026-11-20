// scanner.h: passive NimBLE scan that feeds the device table.
#pragma once
#include <stdint.h>

#include "device_table.h"

namespace scanner {

// Starts NimBLE in observer mode and a continuous passive scan that writes into `table`.
// Returns false if the scan couldn't start.
bool begin(DeviceTable& table);

// Number of times a scan pass ended and was restarted.
uint32_t restarts();

}  // namespace scanner
