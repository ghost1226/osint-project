# OSINT Project: passive ESP32 BLE scanner

Counts and lists nearby Bluetooth Low Energy devices. It is a **listen-only** tool:

- passive scan only (`setActiveScan(false)`), so it never sends a scan request
- never connects to, pairs with, or advertises to any device
- addresses are hashed by default (`HASH_ADDRESSES`), with a fresh random salt each boot

## Authorized use only

Use this only where you are allowed to monitor: your own home, your own property, or a network or space you are authorized to assess. It collects only what devices broadcast publicly. Even so, logging or tracking people's devices can be illegal or a privacy violation depending on where you are and how you use the data. Check your local law, keep logs short-lived, and don't use it to follow or identify people.

## Hardware

| Part | Required | Notes |
|---|---|---|
| ESP32-S3 DevKitC-1 | yes (or a classic ESP32 dev board) | USB-C for flashing and serial |
| SSD1306 128x64 I2C OLED | optional (`ENABLE_OLED`) | 3.3 V module, address 0x3C |
| microSD module (SPI) | optional (`ENABLE_SD`) | FAT32 card |

### Wiring: ESP32-S3 DevKitC-1 (defaults in `src/config.h`)

| OLED | S3 pin | | microSD | S3 pin |
|---|---|---|---|---|
| VCC | 3V3 | | VCC | 3V3 (or 5V if the module has a regulator) |
| GND | GND | | GND | GND |
| SDA | GPIO 8 | | CS | GPIO 10 |
| SCL | GPIO 9 | | MOSI | GPIO 11 |
| | | | SCK | GPIO 12 |
| | | | MISO | GPIO 13 |

### Wiring: classic ESP32 (esp32dev)

| OLED | ESP32 pin | | microSD | ESP32 pin |
|---|---|---|---|---|
| VCC | 3V3 | | VCC | 3V3 (or 5V if the module has a regulator) |
| GND | GND | | GND | GND |
| SDA | GPIO 21 | | CS | GPIO 5 |
| SCL | GPIO 22 | | MOSI | GPIO 23 |
| | | | SCK | GPIO 18 |
| | | | MISO | GPIO 19 |

These are each board's standard Arduino I2C/SPI pins, taken from the Arduino-ESP32 3.3.12 board variants. To change them, edit `OLED_SDA_PIN`, `OLED_SCL_PIN` and the `SD_*_PIN` values in `src/config.h`.

## Software

| Piece | Version |
|---|---|
| PlatformIO Core | 6.2.0 |
| Platform `espressif32` | 8.0.0 (Arduino-ESP32 core 3.3.12) |
| NimBLE-Arduino | 2.5.2 |
| Adafruit SSD1306 / GFX / BusIO | 2.5.17 / 1.13.0 / 1.17.4 |

All versions are pinned in `platformio.ini`.

## Flags (`src/config.h`)

| Flag | Default | What it does |
|---|---|---|
| `ENABLE_OLED` | 0 | live count, breakdown by type, strongest device's vendor and RSSI |
| `ENABLE_SD` | 0 | CSV log, new file per boot, flushed every 30 s |
| `ENABLE_TRACKER_ALERT` | 0 | `ALERT` line when the same tracker address has been around for more than 10 min |
| `HASH_ADDRESSES` | 1 | show and log an 8-hex-digit FNV-1a hash instead of the MAC |
| `HASH_SALT_PER_BOOT` | 1 | random salt each boot, so the hash can't be reversed; the same device gets a new hash after a reboot |
| `MAX_DEVICES` | 200 | table cap; when full, the device seen longest ago is dropped |
| `STALE_MS` | 300000 | entries not heard for 5 min are pruned |
| `PRESENT_WINDOW_MS` | 60000 | "present" means heard in the last 60 s |
| `SUMMARY_INTERVAL_MS` | 10000 | serial summary every 10 s |
| `TRACKER_ALERT_MS` | 600000 | the 10-minute tracker threshold |
| `SD_LOG_INTERVAL_MS` | 10000 | one CSV row per device heard in each 10 s tick |

Every flag can also be set per environment with `build_flags = -DFLAG=value`. The `esp32s3-full` environment turns all three features on this way.

## Build, test, flash

```bash
pio run                      # builds esp32s3, esp32dev and esp32s3-full
pio test -e native           # 21 logic tests on your computer (no board needed)

pio run -e esp32s3 -t upload # flash the S3 (use -e esp32dev for a classic ESP32)
pio device monitor           # serial at 115200; Ctrl+C to exit
```

**On the S3 DevKitC-1, plug into the port labeled UART** (not USB). This build sends `Serial` to UART0 (`ARDUINO_USB_CDC_ON_BOOT=0` in the board definition), so the USB port will flash but show no output in the monitor. If the board doesn't show up for an upload, hold **BOOT**, tap **RESET**, release BOOT, then upload again.

## Serial commands

Type a command and press Enter in the monitor:

| Command | Output |
|---|---|
| `list` | every device in the table, strongest signal first |
| `clear` | empties the table |
| `stats` | uptime, scan restarts, table use, advertisement count, free heap, which features are on |
| `help` | the command list |

## Example output (illustrative)

This shows the format only. It was written before the board was flashed, so replace it with a real capture once you run it.

```
OSINT Project: passive BLE scanner (listen only). Authorized use only.
scan running | oled off | sd off
commands:
  list   all devices in the table, strongest signal first
  ...

[    20 s] 14 devices seen in the last 60 s (table 14/200)
  by type: public 1 | random static 3 | RPA 8 | non-resolvable 2
  top vendors: Apple, Inc. 7 | (no company ID) 4 | Microsoft 2 | Google 1
  note: phones, watches and earbuds rotate random addresses, so these counts
        overstate the number of real devices. Treat them as an upper bound.

list
14 devices (strongest first)
  #  address            type            rssi  best  hits   age_s  vendor                  name / tracker
  1  h:3fa91c07         RPA              -48   -45   212       0  Apple, Inc.
  2  h:c20e5b9a         random static    -61   -58    97       1  -                       LE-Bose QC
  3  h:0b77d4e1         RPA              -74   -70    40       2  Apple, Inc.             [TRACKER]
```

With `ENABLE_TRACKER_ALERT`:

```
ALERT: Apple Find My tracker h:0b77d4e1 (RPA) seen for 10 min, RSSI -74 dBm (best -70)
```

## How it works

- **Address types.** A public address comes from the manufacturer. Random addresses are split by the top two bits of the most significant byte: `11` random static, `01` resolvable private (RPA, rotates on phones about every 15 min), `00` non-resolvable. NimBLE stores the bytes little-endian, so the most significant byte is `getVal()[5]`. A unit test pins this.
- **Overcounting.** One phone that rotates its RPA shows up as several entries until the old ones go stale. Earbuds, watches and laptops add more. Treat the count as an upper bound, not a head count.
- **Vendors.** About 35 common company IDs, with names copied from the Bluetooth SIG Assigned Numbers list.
- **Trackers.** Apple Find My offline-finding payloads (manufacturer data `4C 00 12 19`), Tile (service UUID `FEED`, `FEEC` or `FD84`), and Samsung SmartTag (`FD5A`). An AirTag that is away from its owner keeps the same address for a long time, which is why a 10-minute threshold works. One near its owner rotates.
- **Thread safety.** NimBLE callbacks run on the BLE host task. Every table access goes through a FreeRTOS mutex, and the loop works on a copy (`snapshot`).

## CSV format (`ENABLE_SD`)

`/scan_0001.csv`, `/scan_0002.csv`, ... one new file per boot:

```
timestamp_ms,addr_or_hash,type,rssi,company_id,vendor,name
20412,h:3fa91c07,RPA,-48,0x004C,"Apple, Inc.",
```

`timestamp_ms` is milliseconds since boot, because the board has no clock.

## Project layout

```
platformio.ini
src/config.h          flags and pins
src/main.cpp          summary, serial commands, tracker alerts, OLED/SD ticks
src/scanner.{h,cpp}   passive NimBLE scan, restarts in onScanEnd
src/device_table.{h,cpp}  device table, address classes, FNV-1a
src/vendors.{h,cpp}   company IDs, tracker patterns
src/display.{h,cpp}   SSD1306 screen
src/sdlog.{h,cpp}     CSV logging
test/test_logic/      host unit tests
```
