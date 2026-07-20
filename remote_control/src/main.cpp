#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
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
    Serial.print("[WiFi] Connecting");
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(HOSTNAME);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 40) {
        delay(500);
        Serial.print(".");
        ++attempts;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println();
        Serial.printf("[WiFi] Connected, IP: %s\n", WiFi.localIP().toString().c_str());
    } else {
        Serial.println("[WiFi] Failed to connect. Rebooting...");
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

    // ----- Temperature -----
    server.on("/temp/*", HTTP_GET, [](AsyncWebServerRequest* request) {
        String url = request->url();
        int lastSlash = url.lastIndexOf('/');
        String cmd = "temp/" + (lastSlash == -1 ? String() : url.substring(lastSlash + 1));
        String response = Commands::execute(cmd);
        request->send(response.indexOf("\"error\"") == -1 ? 200 : 400, "application/json", response);
    });

    // ----- Schedule & Timer -----
    // /sched/on/07:00, /sched/off/clear, /timer/on/30, /timer/cancel 등
    // URL 경로에서 맨 앞 '/'만 뗀 것이 그대로 Commands 명령 형식이다.
    auto passThrough = [](AsyncWebServerRequest* request) {
        String cmd = request->url().substring(1);
        String response = Commands::execute(cmd);
        request->send(response.indexOf("\"error\"") == -1 ? 200 : 400, "application/json", response);
    };
    server.on("/sched/*", HTTP_GET, passThrough);
    server.on("/timer/*", HTTP_GET, passThrough);

    // ----- Status -----
    server.on("/status", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::statusJson());
    });

    // ----- Web UI (LittleFS) -----
    server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
        if (LittleFS.exists("/index.html")) {
            request->send(LittleFS, "/index.html", String(), false);
        } else {
            request->send(404, "text/plain", "index.html not found in LittleFS");
        }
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

    Serial.println("\n[ESP32-S3] LG AC Remote starting...");

    if (!LittleFS.begin(true)) {
        Serial.println("[LittleFS] Mount failed, formatting...");
        LittleFS.format();
        LittleFS.begin(true);
    }

    // Bring-up phase: capture the stock remote's IR signal over Serial (plan.md 5장).
    // Flip back to false once LG/LG2 decoding is confirmed and normal control resumes.
    LgAc::enableReceiver(true);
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
