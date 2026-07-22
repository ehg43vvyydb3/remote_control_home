#include "Mqtt.h"
#include "Config.h"
#include "secrets.h"
#include "MqttCert.h"
#include "Commands.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>

namespace Mqtt {

namespace {

WiFiClientSecure secureClient;
PubSubClient client(secureClient);

unsigned long lastReconnectAttempt = 0;
bool wasConnected = false;

void publishStatus() {
    if (!client.publish(MQTT_STATUS_TOPIC, Commands::statusJson().c_str())) {
        Serial.println("[MQTT] status publish failed (payload too large?)");
    }
}

void onMessage(char* topic, uint8_t* payload, unsigned int length) {
    String cmd;
    cmd.reserve(length);
    for (unsigned int i = 0; i < length; ++i) {
        cmd += static_cast<char>(payload[i]);
    }
    Serial.printf("[MQTT] cmd: %s\n", cmd.c_str());
    Commands::execute(cmd);
    publishStatus();
}

bool reconnect() {
    Serial.print("[MQTT] Connecting...");
    String clientId = "esp32ac-" + String(static_cast<uint32_t>(ESP.getEfuseMac()), HEX);
    if (client.connect(clientId.c_str(), MQTT_USER, MQTT_PASS)) {
        Serial.println("connected");
        client.subscribe(MQTT_CMD_TOPIC);
        publishStatus();
        return true;
    }
    Serial.printf("failed, rc=%d\n", client.state());
    return false;
}

} // namespace

void begin() {
    secureClient.setCACert(MQTT_ROOT_CA);
    client.setServer(MQTT_HOST, MQTT_PORT);
    // 기본 256B로는 rules[]가 채워진 status JSON이 넘쳐서 publish가 조용히
    // 실패한다(2026-07-23 실측) - 규칙 최대 8개 + 나머지 필드 여유 있게 잡음.
    client.setBufferSize(1024);
    client.setCallback(onMessage);
}

void loop() {
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }
    if (!client.connected()) {
        if (wasConnected) {
            Serial.printf("[MQTT] Disconnected, state=%d\n", client.state());
            wasConnected = false;
        }
        unsigned long now = millis();
        if (now - lastReconnectAttempt > MQTT_RECONNECT_INTERVAL_MS) {
            lastReconnectAttempt = now;
            wasConnected = reconnect();
        }
        return;
    }
    client.loop();
}

} // namespace Mqtt
