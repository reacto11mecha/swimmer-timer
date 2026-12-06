#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// --- INPUT PINS (External 3.3V Pull-up -> gunakan INPUT) ---
const uint8_t PIN_STARTER = 13; // D13 (Sinyal Start)

// Pemetaan Sinyal 0 s/d Sinyal 8 (Total 9 Lintasan)
const uint8_t NUM_LANES = 9;
const uint8_t PIN_LANES[NUM_LANES] = {
    36, // Sinyal 0 (VP)
    39, // Sinyal 1 (VN)
    34, // Sinyal 2 (D34)
    35, // Sinyal 3 (D35)
    32, // Sinyal 4 (D32)
    33, // Sinyal 5 (D33)
    25, // Sinyal 6 (D25)
    26, // Sinyal 7 (D26)
    27  // Sinyal 8 (D27)
};

// --- I2C PINS (OLED SSD1306) ---
const uint8_t I2C_SDA = 23; // D23
const uint8_t I2C_SCL = 22; // D22

// --- SPI PINS (Ethernet W5500) ---
const uint8_t ETH_SCLK = 21; // D21
const uint8_t ETH_MISO = 17; // TX2
const uint8_t ETH_MOSI = 18; // D18
const uint8_t ETH_CS   = 19; // D19 (SCS)

// --- I2S PINS (DAC PCM5102A) ---
const uint8_t I2S_BCK = 4;   // D4
const uint8_t I2S_LCK = 14;  // D14
const uint8_t I2S_DIN = 16;  // RX2

// --- AUDIO CONFIG ---
#define AUDIO_FILE_PATH   "/start.wav"
#define AUDIO_SAMPLE_RATE 22050

// --- DEFAULT NETWORK & MQTT CONFIG (Fallback jika NVS kosong) ---
#define DEFAULT_MQTT_BROKER    "192.168.0.2"
#define DEFAULT_MQTT_PORT      1883
#define DEFAULT_MQTT_CLIENT_ID "SwimTimerBox_01"
#define DEFAULT_STATIC_IP      "192.168.0.50"
#define DEFAULT_GATEWAY        "192.168.0.1"
#define DEFAULT_SUBNET         "255.255.255.0"
#define DEFAULT_AUDIO_VOLUME   80 // Skala 0 - 100 (%)

// --- MQTT TOPICS ---
#define TOPIC_CMD_SETUP   "swimtimer/cmd/setup"
#define TOPIC_CMD_CONTROL "swimtimer/cmd/control"
#define TOPIC_CMD_PING    "swimtimer/cmd/ping"

#define TOPIC_EVT_START   "swimtimer/evt/start"
#define TOPIC_EVT_LAP     "swimtimer/evt/lap"
#define TOPIC_EVT_PONG    "swimtimer/evt/pong"
#define TOPIC_TELEMETRY   "swimtimer/telemetry"

#define TOPIC_TEST_START  "swimtimer/test/start"
#define TOPIC_TEST_LAP    "swimtimer/test/lap"

// --- STATE MACHINE ---
enum RaceState {
    STATE_READY,
    STATE_RUNNING,
    STATE_STOPPED
};

// --- DATA STRUCTURES ---
struct LapEvent {
    uint8_t lane_number;
    uint32_t elapsed_ms;
};

// Struktur konfigurasi yang disimpan di NVS (Preferences)
struct SystemConfig {
    char mqtt_broker[64];
    uint16_t mqtt_port;
    char mqtt_client_id[32];
    bool use_dhcp;
    char static_ip[16];
    char gateway[16];
    char subnet[16];
    uint8_t audio_volume; // 0 - 100
};

#endif
