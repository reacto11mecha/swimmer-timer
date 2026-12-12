#include <Arduino.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <esp_task_wdt.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "config.h"

extern void mqtt_init();
extern void mqtt_maintain_connection();
extern PubSubClient mqttClient;

extern void hardware_init();
extern void hardware_loop();

QueueHandle_t lapQueue;
volatile RaceState currentState = STATE_READY;
volatile int64_t startTimeUs = 0;
volatile uint32_t stoppedElapsedMs = 0;
volatile bool isMaintenanceMode = false;

volatile bool flagStartMqtt = false;
volatile bool flagPlaySound = false;

volatile bool cachedWifiConnected = false;
volatile bool cachedMqttConnected = false;

const int64_t DEBOUNCE_STARTER_US = 1000000LL; // 1 detik
const int64_t DEBOUNCE_LANE_US    = 3000000LL; // 3 detik
const uint32_t WDT_TIMEOUT_SEC    = 10;

// ISR Starter (Pin 4)
void IRAM_ATTR starter_isr() {
    static int64_t last_starter_time = 0;
    int64_t now = esp_timer_get_time();

    if (currentState == STATE_READY && (now - last_starter_time > DEBOUNCE_STARTER_US)) {
        if (digitalRead(PIN_STARTER) == LOW) {
            startTimeUs = now;
            stoppedElapsedMs = 0;
            currentState = STATE_RUNNING;
            last_starter_time = now;
            flagPlaySound = true; // Selalu bunyikan audio, bebas dari status WiFi/MQTT
            flagStartMqtt = true;
        }
    }
}

// ISR Lane 1-10
void IRAM_ATTR lane_isr(void *arg) {
    if (currentState != STATE_RUNNING) return;
    int64_t lapTimeUs = esp_timer_get_time();
    uint8_t lane = (uint8_t)(uintptr_t)arg;
    if (lane < 1 || lane > NUM_LANES) return;

    static int64_t last_lap_time[NUM_LANES] = {0};

    if (lapTimeUs - last_lap_time[lane - 1] > DEBOUNCE_LANE_US) {
        if (digitalRead(PIN_LANES[lane - 1]) == LOW) {
            last_lap_time[lane - 1] = lapTimeUs;
            int64_t diffUs = lapTimeUs - startTimeUs;

            LapEvent event;
            event.lane_number = lane;
            event.elapsed_ms = (diffUs > 0) ? (uint32_t)(diffUs / 1000LL) : 0;

            BaseType_t xHigherPriorityTaskWoken = pdFALSE;
            xQueueSendFromISR(lapQueue, &event, &xHigherPriorityTaskWoken);
            if (xHigherPriorityTaskWoken) {
                portYIELD_FROM_ISR();
            }
        }
    }
}

// --- FREERTOS TASKS ---
void TaskNetwork(void *pvParameters) {
    mqtt_init();
    esp_task_wdt_add(NULL);

    LapEvent pendingEvent;
    uint32_t lastTelemetryTime = 0;
    char payload[128];

    for (;;) {
        esp_task_wdt_reset();
        mqtt_maintain_connection();

        if (mqttClient.connected()) {
            // 1. Prioritaskan Event Start agar selalu sampai sebelum Lap
            if (flagStartMqtt) {
                JsonDocument doc;
                doc["status"] = "STARTED";
                serializeJson(doc, payload, sizeof(payload));

                const char *topic = isMaintenanceMode ? TOPIC_TEST_START : TOPIC_EVT_START;
                if (mqttClient.publish(topic, payload)) {
                    flagStartMqtt = false;
                }
            }

            // 2. Kirim Event Lap (Peek dulu, baru hapus dari queue jika publish berhasil)
            if (xQueuePeek(lapQueue, &pendingEvent, 0) == pdPASS) {
                JsonDocument doc;
                doc["lane"] = pendingEvent.lane_number;
                doc["elapsed_ms"] = pendingEvent.elapsed_ms;
                serializeJson(doc, payload, sizeof(payload));

                const char *topic = isMaintenanceMode ? TOPIC_TEST_LAP : TOPIC_EVT_LAP;
                if (mqttClient.publish(topic, payload)) {
                    xQueueReceive(lapQueue, &pendingEvent, 0);
                }
            }

            // 3. Kirim Telemetri tiap 3 detik
            uint32_t now = millis();
            if (now - lastTelemetryTime >= 3000) {
                lastTelemetryTime = now;
                JsonDocument doc;
                doc["rssi"] = WiFi.RSSI();
                doc["current_state"] = (currentState == STATE_READY)   ? "READY" :
                                       (currentState == STATE_RUNNING) ? "RUNNING" : "STOPPED";
                doc["is_maintenance"] = (bool)isMaintenanceMode;
                serializeJson(doc, payload, sizeof(payload));

                mqttClient.publish(TOPIC_TELEMETRY, payload);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void TaskHardware(void *pvParameters) {
    hardware_init();
    esp_task_wdt_add(NULL);

    for (;;) {
        esp_task_wdt_reset();
        hardware_loop();
        vTaskDelay(pdMS_TO_TICKS(10)); // Polling 10ms agar trigger audio cepat
    }
}

void setup() {
    Serial.begin(115200);
    delay(150);
    Serial.printf("\n[SYS] Booting SwimTimer v3-robust (reset reason: %d)\n", esp_reset_reason());

    lapQueue = xQueueCreate(40, sizeof(LapEvent));

    pinMode(PIN_STARTER, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_STARTER), starter_isr, FALLING);

    for (int i = 0; i < NUM_LANES; i++) {
        pinMode(PIN_LANES[i], INPUT_PULLUP);
        attachInterruptArg(digitalPinToInterrupt(PIN_LANES[i]), lane_isr, (void *)(uintptr_t)(i + 1), FALLING);
    }

    esp_task_wdt_init(WDT_TIMEOUT_SEC, true);

    xTaskCreatePinnedToCore(TaskNetwork, "NetworkTask", 6144, NULL, 1, NULL, 0);
    xTaskCreatePinnedToCore(TaskHardware, "HardwareTask", 4096, NULL, 2, NULL, 1);
}

void loop() {
    vTaskDelete(NULL);
}
