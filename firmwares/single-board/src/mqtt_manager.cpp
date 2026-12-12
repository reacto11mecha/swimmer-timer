#include <Arduino.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "config.h"

extern volatile RaceState currentState;
extern volatile int64_t startTimeUs;
extern volatile uint32_t stoppedElapsedMs;
extern volatile bool isMaintenanceMode;
extern volatile bool flagPlaySound;
extern volatile bool flagStartMqtt;
extern volatile bool cachedWifiConnected;
extern volatile bool cachedMqttConnected;

const char *WIFI_SSID      = "hitoriejaya";
const char *WIFI_PASS      = "rularulayabalalala";
const char *MQTT_BROKER    = "192.168.0.2";
const int   MQTT_PORT      = 1883;
const char *MQTT_CLIENT_ID = "SwimTimerBox_01";

WiFiClient espClient;
PubSubClient mqttClient(espClient);

static uint32_t lastWifiAttempt = 0;
static uint32_t lastMqttAttempt = 0;

void mqtt_callback(char *topic, byte *payload, unsigned int length) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload, length);
    if (error) return;

    if (strcmp(topic, TOPIC_CMD_CONTROL) == 0) {
        const char *cmd = doc["command"] | "";
        if (strcmp(cmd, "STOP") == 0) {
            if (currentState == STATE_RUNNING) {
                int64_t diffUs = esp_timer_get_time() - startTimeUs;
                stoppedElapsedMs = (diffUs > 0) ? (uint32_t)(diffUs / 1000LL) : 0;
            }
            currentState = STATE_STOPPED;
        } else if (strcmp(cmd, "RESET") == 0) {
            currentState = STATE_READY;
            startTimeUs = 0;
            stoppedElapsedMs = 0;
            flagStartMqtt = false;
        } else if (strcmp(cmd, "MAINTENANCE_ON") == 0) {
            isMaintenanceMode = true;
            currentState = STATE_READY;
            startTimeUs = 0;
            stoppedElapsedMs = 0;
        } else if (strcmp(cmd, "MAINTENANCE_OFF") == 0) {
            isMaintenanceMode = false;
            currentState = STATE_READY;
            startTimeUs = 0;
            stoppedElapsedMs = 0;
        } else if (strcmp(cmd, "TEST_AUDIO") == 0) {
            if (currentState != STATE_RUNNING) {
                flagPlaySound = true;
            }
        }
    } else if (strcmp(topic, TOPIC_CMD_PING) == 0) {
        JsonDocument replyDoc;
        replyDoc["timestamp"] = doc["timestamp"];
        char replyBuf[64];
        serializeJson(replyDoc, replyBuf, sizeof(replyBuf));
        mqttClient.publish(TOPIC_EVT_PONG, replyBuf);
    }
}

void mqtt_init() {
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);         // Matikan modem sleep agar latensi & koneksi stabil
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    lastWifiAttempt = millis();

    mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
    mqttClient.setCallback(mqtt_callback);
    mqttClient.setBufferSize(512);
    mqttClient.setKeepAlive(10);
    mqttClient.setSocketTimeout(2);
}

void mqtt_maintain_connection() {
    uint32_t now = millis();
    bool wifiOk = (WiFi.status() == WL_CONNECTED);
    cachedWifiConnected = wifiOk;

    if (!wifiOk) {
        cachedMqttConnected = false;
        if (now - lastWifiAttempt >= 5000) {
            lastWifiAttempt = now;
            Serial.println("[WIFI] Reconnecting...");
            WiFi.disconnect();
            WiFi.begin(WIFI_SSID, WIFI_PASS);
        }
        return;
    }

    if (!mqttClient.connected()) {
        cachedMqttConnected = false;
        if (now - lastMqttAttempt >= 2000) {
            lastMqttAttempt = now;
            Serial.println("[MQTT] Connecting...");
            if (mqttClient.connect(MQTT_CLIENT_ID)) {
                Serial.println("[MQTT] Connected!");
                mqttClient.subscribe(TOPIC_CMD_SETUP);
                mqttClient.subscribe(TOPIC_CMD_CONTROL);
                mqttClient.subscribe(TOPIC_CMD_PING);
            }
        }
    } else {
        mqttClient.loop();
    }

    cachedMqttConnected = mqttClient.connected();
}
