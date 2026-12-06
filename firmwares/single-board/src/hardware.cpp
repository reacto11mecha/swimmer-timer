#include <Arduino.h>
#include <esp_timer.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <Ethernet.h>
#include <PubSubClient.h>
#include "config.h"

extern volatile RaceState currentState;
extern volatile int64_t startTimeUs;
extern bool isMaintenanceMode;
extern PubSubClient mqttClient;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/U8X8_PIN_NONE);

void hardware_init() {
    Wire.begin(I2C_SDA, I2C_SCL);

    u8g2.begin();
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_ncenB08_tr);
    u8g2.drawStr(15, 32, "Speedzone v4...");
    u8g2.sendBuffer();
}

void hardware_loop() {
    char stopwatchBuffer[16] = "00:00.000";
    if (currentState == STATE_RUNNING) {
        int64_t elapsedUs = esp_timer_get_time() - startTimeUs;
        uint32_t elapsed = (elapsedUs > 0) ? (uint32_t)(elapsedUs / 1000LL) : 0;
        uint32_t ms  = elapsed % 1000;
        uint32_t sec = (elapsed / 1000) % 60;
        uint32_t min = (elapsed / 60000);
        snprintf(stopwatchBuffer, sizeof(stopwatchBuffer), "%02lu:%02lu.%03lu", min, sec, ms);
    }

    u8g2.clearBuffer();

    // --- Top Bar: IP & Status MQTT ---
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.setCursor(0, 7);
    if (Ethernet.linkStatus() == LinkON) {
        u8g2.print(Ethernet.localIP());
    } else {
        u8g2.print("NO CABLE");
    }

    u8g2.setCursor(98, 7);
    u8g2.print(mqttClient.connected() ? "MQTT" : "DISC");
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
