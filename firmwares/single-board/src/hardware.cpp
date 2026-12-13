#include <Arduino.h>
#include <esp_timer.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <RTClib.h>
#include "config.h"

extern volatile RaceState currentState;
extern volatile int64_t startTimeUs;
extern volatile uint32_t stoppedElapsedMs;
extern volatile bool isMaintenanceMode;
extern volatile bool cachedWifiConnected;
extern volatile bool cachedMqttConnected;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(
    U8G2_R0,
    /* reset=*/U8X8_PIN_NONE,
    /* clock=*/I2C_SCL,
    /* data=*/I2C_SDA
);
RTC_DS3231 rtc;

static bool rtcReady = false;
static char currentTimeStr[6] = "--:--";

void hardware_init() {
    Wire.begin(I2C_SDA, I2C_SCL);
    Wire.setTimeOut(50);

    u8g2.begin();
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_ncenB08_tr);
    u8g2.drawStr(20, 30, "System Booting...");
    u8g2.sendBuffer();

    if (!rtc.begin(&Wire)) {
        Serial.println("[RTC] Tidak terdeteksi, jam dinonaktifkan.");
        rtcReady = false;
    } else {
        rtcReady = true;
        if (rtc.lostPower()) {
            rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
        }
    }
}

void hardware_loop() {
    uint32_t nowMs = millis();

    // Baca waktu RTC tiap 1 detik
    static uint32_t lastRtcRead = 0;
    if (rtcReady && (nowMs - lastRtcRead >= 1000 || lastRtcRead == 0)) {
        lastRtcRead = nowMs;
        DateTime now = rtc.now();
        snprintf(currentTimeStr, sizeof(currentTimeStr), "%02d:%02d", now.hour(), now.minute());
    }

    uint32_t elapsed = 0;
    if (currentState == STATE_RUNNING) {
        int64_t diffUs = esp_timer_get_time() - startTimeUs;
        elapsed = (diffUs > 0) ? (uint32_t)(diffUs / 1000LL) : 0;
    } else if (currentState == STATE_STOPPED) {
        elapsed = stoppedElapsedMs;
    }

    uint32_t ms  = elapsed % 1000;
    uint32_t sec = (elapsed / 1000) % 60;
    uint32_t min = elapsed / 60000;
    char stopwatchBuffer[16];
    snprintf(stopwatchBuffer, sizeof(stopwatchBuffer), "%02lu:%02lu.%03lu",
             (unsigned long)min, (unsigned long)sec, (unsigned long)ms);

    u8g2.clearBuffer();

    // --- Top Bar ---
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.setCursor(0, 7);
    u8g2.print(currentTimeStr);

    const char *netStr = cachedMqttConnected ? "MQTT" :
                         cachedWifiConnected ? "WIFI" : "OFF";
    uint8_t nw = u8g2.getStrWidth(netStr);
    u8g2.setCursor(128 - nw, 7);
    u8g2.print(netStr);
    u8g2.drawHLine(0, 10, 128);

    // --- State Indicator ---
    u8g2.setFont(u8g2_font_ncenB10_tr);
    const char *stateStr = (currentState == STATE_READY)   ? (isMaintenanceMode ? "TEST READY" : "READY") :
                           (currentState == STATE_RUNNING) ? "RUNNING" : "STOPPED";
    uint8_t sw = u8g2.getStrWidth(stateStr);
    u8g2.setCursor((128 - sw) / 2, 28);
    u8g2.print(stateStr);

    // --- Stopwatch ---
    u8g2.setFont(u8g2_font_logisoso16_tr);
    uint8_t tw = u8g2.getStrWidth(stopwatchBuffer);
    u8g2.setCursor((128 - tw) / 2, 55);
    u8g2.print(stopwatchBuffer);

    u8g2.sendBuffer();
}
