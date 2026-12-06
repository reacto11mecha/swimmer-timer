#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include "config.h"

extern volatile int64_t startTimeUs;
extern volatile RaceState currentState;
extern volatile uint32_t startTimeMs;
extern bool isMaintenanceMode;
extern TaskHandle_t audioTaskHandle;

SystemConfig sysConfig;
Preferences prefs;

byte mac[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0x01};
EthernetClient ethClient;
PubSubClient mqttClient(ethClient);

// Wrapper untuk kompatibilitas EthernetServer dengan Server.h bawaan ESP32
class ESP32EthernetServer : public EthernetServer {
public:
    ESP32EthernetServer(uint16_t port) : EthernetServer(port) {}
    void begin(uint16_t port = 0) override {
        EthernetServer::begin();
    }
};

ESP32EthernetServer webServer(80);

static uint32_t lastMqttReconnectAttempt = 0;

// --- NVS CONFIG MANAGEMENT ---
void config_load() {
    prefs.begin("swimtimer", true);
    strlcpy(sysConfig.mqtt_broker, prefs.getString("broker", DEFAULT_MQTT_BROKER).c_str(), sizeof(sysConfig.mqtt_broker));
    sysConfig.mqtt_port = prefs.getUShort("port", DEFAULT_MQTT_PORT);
    strlcpy(sysConfig.mqtt_client_id, prefs.getString("cid", DEFAULT_MQTT_CLIENT_ID).c_str(), sizeof(sysConfig.mqtt_client_id));
    sysConfig.use_dhcp = prefs.getBool("dhcp", true);
    strlcpy(sysConfig.static_ip, prefs.getString("ip", DEFAULT_STATIC_IP).c_str(), sizeof(sysConfig.static_ip));
    strlcpy(sysConfig.gateway, prefs.getString("gw", DEFAULT_GATEWAY).c_str(), sizeof(sysConfig.gateway));
    strlcpy(sysConfig.subnet, prefs.getString("sn", DEFAULT_SUBNET).c_str(), sizeof(sysConfig.subnet));
    sysConfig.audio_volume = prefs.getUChar("vol", DEFAULT_AUDIO_VOLUME);
    prefs.end();
}

void config_save() {
    prefs.begin("swimtimer", false);
    prefs.putString("broker", sysConfig.mqtt_broker);
    prefs.putUShort("port", sysConfig.mqtt_port);
    prefs.putString("cid", sysConfig.mqtt_client_id);
    prefs.putBool("dhcp", sysConfig.use_dhcp);
    prefs.putString("ip", sysConfig.static_ip);
    prefs.putString("gw", sysConfig.gateway);
    prefs.putString("sn", sysConfig.subnet);
    prefs.putUChar("vol", sysConfig.audio_volume);
    prefs.end();
}

// --- MQTT CALLBACK ---
void mqtt_callback(char *topic, byte *payload, unsigned int length) {
    String msg;
    msg.reserve(length);
    for (unsigned int i = 0; i < length; i++) {
        msg += (char)payload[i];
    }

    JsonDocument doc;
    if (deserializeJson(doc, msg)) return;

    String topicStr = String(topic);

    if (topicStr == TOPIC_CMD_CONTROL) {
        String cmd = doc["command"].as<String>();
        if (cmd == "STOP") {
            currentState = STATE_STOPPED;
        } else if (cmd == "RESET") {
            currentState = STATE_READY;
            startTimeUs = 0;
        } else if (cmd == "MAINTENANCE_ON") {
            isMaintenanceMode = true;
            currentState = STATE_READY;
            startTimeUs = 0;
        } else if (cmd == "MAINTENANCE_OFF") {
            isMaintenanceMode = false;
            currentState = STATE_READY;
            startTimeUs = 0;
        } else if (cmd == "TEST_AUDIO" && audioTaskHandle != nullptr) {
            xTaskNotifyGive(audioTaskHandle);
        }
    } else if (topicStr == TOPIC_CMD_SETUP) {
        if (doc["volume"].is<int>()) {
            sysConfig.audio_volume = constrain(doc["volume"].as<int>(), 0, 100);
            config_save();
        }
    } else if (topicStr == TOPIC_CMD_PING) {
        JsonDocument replyDoc;
        replyDoc["timestamp"] = doc["timestamp"];
        String replyStr;
        serializeJson(replyDoc, replyStr);
        mqttClient.publish(TOPIC_EVT_PONG, replyStr.c_str());
    }
}

// --- ETHERNET & MQTT INIT ---
void network_init() {
    config_load();

    // Inisialisasi SPI kustom untuk W5500
    SPI.begin(ETH_SCLK, ETH_MISO, ETH_MOSI, ETH_CS);
    Ethernet.init(ETH_CS);

    IPAddress ip, gw, sn;
    if (sysConfig.use_dhcp) {
        Serial.println("[NET] Meminta IP via DHCP...");
        if (Ethernet.begin(mac, 5000, 2000) == 0) {
            Serial.println("[NET] DHCP gagal, fallback ke Static IP.");
            ip.fromString(sysConfig.static_ip);
            gw.fromString(sysConfig.gateway);
            sn.fromString(sysConfig.subnet);
            Ethernet.begin(mac, ip, gw, gw, sn);
        }
    } else {
        ip.fromString(sysConfig.static_ip);
        gw.fromString(sysConfig.gateway);
        sn.fromString(sysConfig.subnet);
        Ethernet.begin(mac, ip, gw, gw, sn);
    }

    Serial.print("[NET] IP Address: ");
    Serial.println(Ethernet.localIP());

    webServer.begin();

    mqttClient.setServer(sysConfig.mqtt_broker, sysConfig.mqtt_port);
    mqttClient.setCallback(mqtt_callback);
    mqttClient.setBufferSize(512);
    mqttClient.setSocketTimeout(1); // Cegah blocking lama jika broker mati
}

// --- SIMPLE HTTP CONFIG SERVER ---
static String getQueryParam(const String &req, const String &key) {
    int startIdx = req.indexOf(key + "=");
    if (startIdx == -1) return "";
    startIdx += key.length() + 1;
    int endIdx = req.indexOf('&', startIdx);
    int spaceIdx = req.indexOf(' ', startIdx);
    if (endIdx == -1 || (spaceIdx != -1 && spaceIdx < endIdx)) endIdx = spaceIdx;
    return req.substring(startIdx, endIdx);
}

static void handle_web_client() {
    // Nonaktifkan layanan web saat lomba sedang berjalan
    if (currentState == STATE_RUNNING) return;

    EthernetClient client = webServer.available();
    if (!client) return;

    String reqLine = "";
    uint32_t timeout = millis() + 200;
    while (client.connected() && millis() < timeout) {
        if (client.available()) {
            char c = client.read();
            if (c == '\n') break;
            if (c != '\r') reqLine += c;
        }
    }

    bool saved = false;
    if (reqLine.startsWith("GET /save?")) {
        String broker = getQueryParam(reqLine, "broker");
        String port   = getQueryParam(reqLine, "port");
        String cid    = getQueryParam(reqLine, "cid");
        String dhcp   = getQueryParam(reqLine, "dhcp");
        String ip     = getQueryParam(reqLine, "ip");
        String vol    = getQueryParam(reqLine, "vol");

        if (broker.length() > 0) strlcpy(sysConfig.mqtt_broker, broker.c_str(), sizeof(sysConfig.mqtt_broker));
        if (port.length() > 0)   sysConfig.mqtt_port = port.toInt();
        if (cid.length() > 0)    strlcpy(sysConfig.mqtt_client_id, cid.c_str(), sizeof(sysConfig.mqtt_client_id));
        sysConfig.use_dhcp = (dhcp == "1");
        if (ip.length() > 0)     strlcpy(sysConfig.static_ip, ip.c_str(), sizeof(sysConfig.static_ip));
        if (vol.length() > 0)    sysConfig.audio_volume = constrain(vol.toInt(), 0, 100);

        config_save();
        saved = true;
    } else if (reqLine.startsWith("GET /testaudio")) {
        if (audioTaskHandle != nullptr) xTaskNotifyGive(audioTaskHandle);
    }

    // Kirim response HTML ringan
    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: text/html");
    client.println("Connection: close");
    client.println();
    client.println("<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>");
    client.println("<title>SwimTimer v4 Config</title><style>body{font-family:sans-serif;max-width:400px;margin:20px auto;padding:0 15px}input,select{width:100%;padding:8px;margin:5px 0 12px;box-sizing:border-box}button{padding:10px 15px;cursor:pointer}</style></head><body>");
    client.println("<h2>SwimTimer v4 Setup</h2>");
    if (saved) {
        client.println("<p style='color:green'><b>Tersimpan! Rebooting ESP32...</b></p></body></html>");
        client.stop();
        delay(300);
        ESP.restart();
        return;
    }
    client.println("<form action='/save' method='GET'>");
    client.printf("MQTT Broker:<input name='broker' value='%s'>", sysConfig.mqtt_broker);
    client.printf("MQTT Port:<input name='port' type='number' value='%u'>", sysConfig.mqtt_port);
    client.printf("Client ID:<input name='cid' value='%s'>", sysConfig.mqtt_client_id);
    client.printf("IP Mode:<select name='dhcp'><option value='1'%s>DHCP</option><option value='0'%s>Static IP</option></select>",
                  sysConfig.use_dhcp ? " selected" : "", !sysConfig.use_dhcp ? " selected" : "");
    client.printf("Static IP:<input name='ip' value='%s'>", sysConfig.static_ip);
    client.printf("Audio Volume (0-100%%):<input name='vol' type='number' min='0' max='100' value='%u'>", sysConfig.audio_volume);
    client.println("<button type='submit'>Save & Reboot</button> ");
    client.println("<a href='/testaudio'><button type='button'>Test Audio</button></a>");
    client.println("</form></body></html>");
    client.stop();
}

void network_maintain() {
    if (sysConfig.use_dhcp) {
        Ethernet.maintain();
    }

    handle_web_client();

    if (Ethernet.linkStatus() == LinkON) {
        if (!mqttClient.connected()) {
            uint32_t now = millis();
            if (now - lastMqttReconnectAttempt > 3000) {
                lastMqttReconnectAttempt = now;
                if (mqttClient.connect(sysConfig.mqtt_client_id)) {
                    mqttClient.subscribe(TOPIC_CMD_SETUP);
                    mqttClient.subscribe(TOPIC_CMD_CONTROL);
                    mqttClient.subscribe(TOPIC_CMD_PING);
                }
            }
        } else {
            mqttClient.loop();
        }
    }
}
