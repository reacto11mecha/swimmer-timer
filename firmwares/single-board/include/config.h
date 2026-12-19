#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// --- PIN DEFINITIONS (Sesuai Skematik 16 Lane) ---
const uint8_t NUM_LANES = 16;
const uint8_t PIN_STARTER = 36; // VP

// Urutan: Sinyal 1 s/d Sinyal 16
const uint8_t PIN_LANES[NUM_LANES] = {
    4,  // Sinyal 1  (D4)
    18, // Sinyal 2  (D18)
    19, // Sinyal 3  (D19)
    21, // Sinyal 4  (D21)
    22, // Sinyal 5  (D22)
    23, // Sinyal 6  (D23)
    13, // Sinyal 7  (D13)
    14, // Sinyal 8  (D14)
    27, // Sinyal 9  (D27)
    26, // Sinyal 10 (D26)
    25, // Sinyal 11 (D25)
    33, // Sinyal 12 (D33)
    32, // Sinyal 13 (D32)
    35, // Sinyal 14 (D35)
    34, // Sinyal 15 (D34)
    39  // Sinyal 16 (VN)
};

// UART2 untuk DFPlayer
const uint8_t DFPLAYER_RX = 16; // RX2
const uint8_t DFPLAYER_TX = 17; // TX2 (lewat R1 1k Ohm)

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
