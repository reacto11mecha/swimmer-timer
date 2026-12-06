#include <Arduino.h>
#include <esp_timer.h>
#include <Ethernet.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "config.h"

volatile bool flagStartTriggered = false;
bool isMaintenanceMode = false;

extern void network_init();
extern void network_maintain();
extern PubSubClient mqttClient;

extern void hardware_init();
extern void hardware_loop();

extern void TaskAudio(void *pvParameters);
extern TaskHandle_t audioTaskHandle;

QueueHandle_t lapQueue;
volatile RaceState currentState = STATE_READY;
volatile int64_t startTimeUs = 0;

const int64_t DEBOUNCE_STARTER_US = 1000000LL; // 1 detik
const int64_t DEBOUNCE_LANE_US    = 3000000LL; // 3 detik

// ISR Starter (Active-LOW, FALLING)
void IRAM_ATTR starter_isr() {
    static int64_t last_starter_time = 0;
    int64_t now = esp_timer_get_time();

    if (currentState == STATE_READY && (now - last_starter_time > DEBOUNCE_STARTER_US)) {
        if (digitalRead(PIN_STARTER) == LOW) {
            startTimeUs = now;
            currentState = STATE_RUNNING;
            last_starter_time = now;
            flagStartTriggered = true;

            // Bangunkan TaskAudio seketika (< 2ms)
            BaseType_t xHigherPriorityTaskWoken = pdFALSE;
            if (audioTaskHandle != nullptr) {
                vTaskNotifyGiveFromISR(audioTaskHandle, &xHigherPriorityTaskWoken);
                if (xHigherPriorityTaskWoken) {
                    portYIELD_FROM_ISR();
                }
            }
        }
    }
}

// ISR Lane 1-9 (Active-LOW, FALLING)
void IRAM_ATTR lane_isr(void *arg) {
    if (currentState != STATE_RUNNING) return;
    int64_t lapTimeUs = esp_timer_get_time();
    uint8_t lane = (uint32_t)arg; // 1-indexed (1..9)

    static int64_t last_lap_time[NUM_LANES] = {0};

    if (lapTimeUs - last_lap_time[lane - 1] > DEBOUNCE_LANE_US) {
        if (digitalRead(PIN_LANES[lane - 1]) == LOW) {
            last_lap_time[lane - 1] = lapTimeUs;
            LapEvent event;
            event.lane_number = lane;
            event.elapsed_ms = (uint32_t)((lapTimeUs - startTimeUs) / 1000LL);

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
    network_init();
    LapEvent receivedEvent;
    uint32_t lastTelemetryTime = 0;

    for (;;) {
        network_maintain();

        if (mqttClient.connected()) {
            // 1. Kirim Event Lap
            if (xQueueReceive(lapQueue, &receivedEvent, 0) == pdPASS) {
                JsonDocument doc;
                doc["lane"] = receivedEvent.lane_number;
                doc["elapsed_ms"] = receivedEvent.elapsed_ms;
                String payload;
                serializeJson(doc, payload);

                mqttClient.publish(isMaintenanceMode ? TOPIC_TEST_LAP : TOPIC_EVT_LAP, payload.c_str());
            }

            // 2. Kirim Event Start
            if (flagStartTriggered) {
                flagStartTriggered = false;

                JsonDocument doc;
                doc["status"] = "STARTED";
                String payload;
                serializeJson(doc, payload);

                mqttClient.publish(isMaintenanceMode ? TOPIC_TEST_START : TOPIC_EVT_START, payload.c_str());
            }

            // 3. Kirim Telemetri tiap 3 detik
            uint32_t now = millis();
            if (now - lastTelemetryTime > 3000) {
                lastTelemetryTime = now;
                JsonDocument doc;
                doc["eth_link"] = (Ethernet.linkStatus() == LinkON);
                doc["ip"] = Ethernet.localIP().toString();
                doc["current_state"] = (currentState == STATE_READY)   ? "READY" :
                                       (currentState == STATE_RUNNING) ? "RUNNING" : "STOPPED";
                doc["is_maintenance"] = isMaintenanceMode;

                String payload;
                serializeJson(doc, payload);
                mqttClient.publish(TOPIC_TELEMETRY, payload.c_str());
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void TaskHardware(void *pvParameters) {
    hardware_init();
    for (;;) {
        hardware_loop();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void setup() {
    Serial.begin(115200);
    lapQueue = xQueueCreate(20, sizeof(LapEvent));

    // Semua input menggunakan eksternal pull-up 3.3V
    pinMode(PIN_STARTER, INPUT);
    attachInterrupt(digitalPinToInterrupt(PIN_STARTER), starter_isr, FALLING);

    for (int i = 0; i < NUM_LANES; i++) {
        pinMode(PIN_LANES[i], INPUT);
        attachInterruptArg(digitalPinToInterrupt(PIN_LANES[i]), lane_isr, (void *)(uint32_t)(i + 1), FALLING);
    }

    // Core 0: Ethernet, MQTT & Web Server
    xTaskCreatePinnedToCore(TaskNetwork, "NetworkTask", 6144, NULL, 1, NULL, 0);

    // Core 1: Audio (Prioritas 3 - Tertinggi) & OLED (Prioritas 1)
    xTaskCreatePinnedToCore(TaskAudio, "AudioTask", 4096, NULL, 3, &audioTaskHandle, 1);
    xTaskCreatePinnedToCore(TaskHardware, "HardwareTask", 4096, NULL, 1, NULL, 1);
}

void loop() {
    vTaskDelete(NULL);
}
