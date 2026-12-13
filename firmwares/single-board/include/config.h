#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// --- PIN DEFINITIONS ---
const uint8_t NUM_LANES = 9;
const uint8_t PIN_STARTER = 4;
const uint8_t PIN_LANES[NUM_LANES] = {13, 14, 27, 26, 25, 33, 32, 18, 19};
// Jika butuh lane 10 (pastikan kabel PCM di pin 23 sudah dicabut):
// const uint8_t NUM_LANES = 10;
// const uint8_t PIN_LANES[NUM_LANES] = {13, 14, 27, 26, 25, 33, 32, 18, 19, 23};

// I2C untuk OLED & RTC
const uint8_t I2C_SDA = 21;
const uint8_t I2C_SCL = 22;

// --- MQTT TOPICS ---
#define TOPIC_CMD_SETUP   "swimtimer/cmd/setup"
#define TOPIC_CMD_CONTROL "swimtimer/cmd/control"
#define TOPIC_CMD_PING    "swimtimer/cmd/ping"
#define TOPIC_EVT_START   "swimtimer/evt/start"
#define TOPIC_EVT_LAP     "swimtimer/evt/lap"
#define TOPIC_EVT_PONG    "swimtimer/evt/pong"
#define TOPIC_TEST_START  "swimtimer/test/start"
#define TOPIC_TEST_LAP    "swimtimer/test/lap"
#define TOPIC_TELEMETRY   "swimtimer/telemetry"

// --- STATE MACHINE ---
enum RaceState {
    STATE_READY,
    STATE_RUNNING,
    STATE_STOPPED
};

// --- DATA STRUCTURES (Untuk FreeRTOS Queue) ---
struct LapEvent {
    uint8_t lane_number;
    uint32_t elapsed_ms;
};

#endif
