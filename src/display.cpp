// display.cpp: SSD1306 screen, compiled only when ENABLE_OLED is 1.
#include "display.h"

#if ENABLE_OLED
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <Wire.h>

namespace display {
namespace {

constexpr int kWidth = 128;
constexpr int kHeight = 64;
Adafruit_SSD1306 gOled(kWidth, kHeight, &Wire, -1);
bool gReady = false;

size_t typeCount(const DisplayData& d, AddrType t) { return d.byType[static_cast<size_t>(t)]; }

}  // namespace

bool begin() {
    Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
    gReady = gOled.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR);
    if (gReady) {
        gOled.clearDisplay();
        gOled.setTextColor(SSD1306_WHITE);
        gOled.setTextSize(1);
        gOled.setCursor(0, 0);
        gOled.print("BLE scanner starting");
        gOled.display();
    }
    return gReady;
}

void show(const DisplayData& d) {
    if (!gReady) return;
    gOled.clearDisplay();

    gOled.setTextSize(2);
    gOled.setCursor(0, 0);
    gOled.printf("%u", static_cast<unsigned>(d.present));
    gOled.setTextSize(1);
    gOled.setCursor(52, 4);
    gOled.print("devices/60s");

    gOled.setCursor(0, 20);
    gOled.printf("Pub %-3u Stat %u", static_cast<unsigned>(typeCount(d, AddrType::Public)),
                 static_cast<unsigned>(typeCount(d, AddrType::RandomStatic)));
    gOled.setCursor(0, 30);
    gOled.printf("RPA %-3u NRPA %u", static_cast<unsigned>(typeCount(d, AddrType::ResolvablePrivate)),
                 static_cast<unsigned>(typeCount(d, AddrType::NonResolvable)));

    gOled.setCursor(0, 44);
    if (d.hasStrongest) {
        char vendor[22];
        snprintf(vendor, sizeof(vendor), "%s", d.strongestVendor);  // 21 chars fit on one line
        gOled.print(vendor);
        gOled.setCursor(0, 54);
        gOled.printf("strongest %d dBm", d.strongestRssi);
    } else {
        gOled.print("no devices yet");
    }
    gOled.display();
}

}  // namespace display
#endif  // ENABLE_OLED
