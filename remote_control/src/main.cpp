#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>

#include "Config.h"
#include "LgAc.h"
#include "secrets.h"
#include "Commands.h"
#include "Mqtt.h"
#include "Schedule.h"
#include "RoomSensor.h"

// ============================================================
// main.cpp - setup()/loop(), Wi-Fi 연결, HTTP 라우팅
// ============================================================

namespace {

AsyncWebServer server(HTTP_PORT);

void setupWiFi() {
    Serial.printf("[WiFi] SSID=\"%s\" connecting", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(HOSTNAME);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
#if defined(BOARD_C3_SUPERMINI)
    // C3 SuperMini 클론 개체차 RF 결함: 최대 TX 파워에서 WPA2 핸드셰이크가 AUTH_EXPIRE로
    // 무한 반복됨(-36dBm 초근접 AP에서도 재현). begin() 직후 호출해야 하며(이전엔 무시됨),
    // 낮은 값을 계속 유지해야 한다 - remote_relay 프로젝트에서 동일 보드로 실측 확인됨.
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 40) {
        delay(500);
        Serial.print(".");
        if (attempts % 10 == 9) {
            Serial.printf("[status=%d]", WiFi.status());
        }
        ++attempts;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println();
        Serial.printf("[WiFi] Connected, IP: %s, RSSI: %d\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
    } else {
        Serial.printf("\n[WiFi] Failed to connect, final status=%d. Rebooting...\n", WiFi.status());
        ESP.restart();
    }
}

void setupRoutes() {
    // ----- Power -----
    server.on("/power/on", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("power/on"));
    });

    server.on("/power/off", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("power/off"));
    });

    // ----- Mode -----
    server.on("/mode/cool", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("mode/cool"));
    });

    server.on("/mode/dry", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("mode/dry"));
    });

    server.on("/mode/fan", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("mode/fan"));
    });

    server.on("/mode/auto", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("mode/auto"));
    });

    // ----- Fan speed -----
    server.on("/fan/low", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("fan/low"));
    });

    server.on("/fan/mid", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("fan/mid"));
    });

    server.on("/fan/high", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("fan/high"));
    });

    server.on("/fan/auto", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("fan/auto"));
    });

    // ----- Swing (상하/좌우바람) -----
    server.on("/swing/v/toggle", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("swing/v/toggle"));
    });

    server.on("/swing/h/toggle", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("swing/h/toggle"));
    });

    // ----- Temperature -----
    server.on("/temp/*", HTTP_GET, [](AsyncWebServerRequest* request) {
        String url = request->url();
        int lastSlash = url.lastIndexOf('/');
        String cmd = "temp/" + (lastSlash == -1 ? String() : url.substring(lastSlash + 1));
        String response = Commands::execute(cmd);
        request->send(response.indexOf("\"error\"") == -1 ? 200 : 400, "application/json", response);
    });

    // ----- Schedule & Timer & Rule -----
    // /sched/on/07:00, /sched/off/clear, /timer/on/30, /timer/cancel,
    // /rule/add/on/ge:28/off/and, /rule/remove/0 등. URL 경로에서 맨 앞 '/'만 뗀
    // 것이 그대로 Commands 명령 형식이다.
    auto passThrough = [](AsyncWebServerRequest* request) {
        String cmd = request->url().substring(1);
        String response = Commands::execute(cmd);
        request->send(response.indexOf("\"error\"") == -1 ? 200 : 400, "application/json", response);
    };
    server.on("/sched/*", HTTP_GET, passThrough);
    server.on("/timer/*", HTTP_GET, passThrough);
    server.on("/rule/*", HTTP_GET, passThrough);
    server.on("/blowoff/*", HTTP_GET, passThrough);

    // ----- Status -----
    server.on("/status", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::statusJson());
    });

    server.onNotFound([](AsyncWebServerRequest* request) {
        request->send(404, "application/json", R"({"error":"not found"})");
    });
}

} // namespace

void setup() {
    Serial.begin(115200);
    // No wait-for-host loop here: this board runs headless in the field,
    // so it must boot even when no serial monitor is ever attached.
    delay(100);

    Serial.printf("\n[%s] LG AC Remote starting...\n", HOSTNAME);

    // 거실(HAS_IR_RX=true)만 수신 모듈이 있음 - 학습/캡처/디버깅용으로 계속 켜둔다.
    // 안방(HAS_IR_RX=false)은 수신 모듈 자체가 배선 안 돼 있어서 항상 꺼둔다.
    LgAc::enableReceiver(HAS_IR_RX);
    LgAc::begin();
    setupWiFi();

    if (!MDNS.begin(HOSTNAME)) {
        Serial.println("[mDNS] Error setting up MDNS responder!");
    } else {
        Serial.printf("[mDNS] http://%s.local\n", HOSTNAME);
    }

    setupRoutes();
    server.begin();
    Serial.println("[HTTP] Server started");

    Mqtt::begin();
    Schedule::begin();
    RoomSensor::begin();
}

void loop() {
    // 개발 중 수신 테스트용 (필요 시 LgAc::enableReceiver(true) 호출)
    LgAc::handleReceiver();
    Mqtt::loop();
    Schedule::loop();
    RoomSensor::loop();
    delay(1);
}
