// config.h: every compile-time flag and pin for the scanner.
// Each value is #ifndef-guarded so a PlatformIO env can override it with -D.
#pragma once

// ---------------------------------------------------------------- features
#ifndef ENABLE_OLED
#define ENABLE_OLED 0            // SSD1306 128x64 I2C display
#endif
#ifndef ENABLE_SD
#define ENABLE_SD 0              // microSD CSV logging over SPI
#endif
#ifndef ENABLE_TRACKER_ALERT
#define ENABLE_TRACKER_ALERT 0   // ALERT line for long-lived tracker advertisements
#endif

// ---------------------------------------------------------------- privacy
#ifndef HASH_ADDRESSES
#define HASH_ADDRESSES 1         // show/log a short FNV-1a hash instead of the raw MAC
#endif
#ifndef HASH_SALT_PER_BOOT
#define HASH_SALT_PER_BOOT 1     // random salt each boot: hashes can't be reversed, but change across reboots
#endif

// ---------------------------------------------------------------- serial
#ifndef SERIAL_BAUD
#define SERIAL_BAUD 115200
#endif

// ---------------------------------------------------------------- scanning
#ifndef SCAN_DURATION_MS
#define SCAN_DURATION_MS 30000   // one scan pass; restarted in onScanEnd
#endif
#ifndef SCAN_INTERVAL_MS
#define SCAN_INTERVAL_MS 100
#endif
#ifndef SCAN_WINDOW_MS
#define SCAN_WINDOW_MS 100       // window == interval: listen 100% of the time
#endif

// ---------------------------------------------------------------- device table
#ifndef MAX_DEVICES
#define MAX_DEVICES 200          // table cap; oldest entry is evicted when full
#endif
#ifndef STALE_MS
#define STALE_MS 300000UL        // prune entries not seen for 5 minutes
#endif
#ifndef PRESENT_WINDOW_MS
#define PRESENT_WINDOW_MS 60000UL  // "present" = seen in the last 60 s
#endif
#ifndef DEVICE_NAME_LEN
#define DEVICE_NAME_LEN 20
#endif

// ---------------------------------------------------------------- reporting
#ifndef SUMMARY_INTERVAL_MS
#define SUMMARY_INTERVAL_MS 10000UL
#endif
#ifndef TOP_VENDORS
#define TOP_VENDORS 5
#endif
#ifndef TRACKER_ALERT_MS
#define TRACKER_ALERT_MS 600000UL  // same tracker address seen for more than 10 minutes
#endif

// ---------------------------------------------------------------- OLED (ENABLE_OLED)
#ifndef OLED_I2C_ADDR
#define OLED_I2C_ADDR 0x3C
#endif
#ifndef OLED_REFRESH_MS
#define OLED_REFRESH_MS 1000UL
#endif

// ---------------------------------------------------------------- SD (ENABLE_SD)
#ifndef SD_LOG_INTERVAL_MS
#define SD_LOG_INTERVAL_MS 10000UL  // one row per device seen in each 10 s tick
#endif
#ifndef SD_FLUSH_MS
#define SD_FLUSH_MS 30000UL
#endif

// ---------------------------------------------------------------- pins
// Defaults are each board's standard Arduino I2C / SPI pins. Change them to match your wiring.
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  #ifndef OLED_SDA_PIN
  #define OLED_SDA_PIN 8
  #endif
  #ifndef OLED_SCL_PIN
  #define OLED_SCL_PIN 9
  #endif
  #ifndef SD_CS_PIN
  #define SD_CS_PIN 10
  #endif
  #ifndef SD_MOSI_PIN
  #define SD_MOSI_PIN 11
  #endif
  #ifndef SD_SCK_PIN
  #define SD_SCK_PIN 12
  #endif
  #ifndef SD_MISO_PIN
  #define SD_MISO_PIN 13
  #endif
#else  // classic ESP32 (esp32dev) and anything else
  #ifndef OLED_SDA_PIN
  #define OLED_SDA_PIN 21
  #endif
  #ifndef OLED_SCL_PIN
  #define OLED_SCL_PIN 22
  #endif
  #ifndef SD_CS_PIN
  #define SD_CS_PIN 5
  #endif
  #ifndef SD_MOSI_PIN
  #define SD_MOSI_PIN 23
  #endif
  #ifndef SD_SCK_PIN
  #define SD_SCK_PIN 18
  #endif
  #ifndef SD_MISO_PIN
  #define SD_MISO_PIN 19
  #endif
#endif
