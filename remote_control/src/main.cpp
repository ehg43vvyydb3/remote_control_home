#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>

#include "Config.h"
#include "LgAc.h"
#include "secrets.h"

// ============================================================
// main.cpp - setup()/loop(), Wi-Fi 연결, HTTP 라우팅
// ============================================================

namespace {

AsyncWebServer server(HTTP_PORT);

String modeToString(LgAc::Mode mode) {
    switch (mode) {
        case LgAc::Mode::COOL: return "cool";
        case LgAc::Mode::DRY:  return "dry";
        case LgAc::Mode::FAN:  return "fan";
        case LgAc::Mode::AUTO: return "auto";
        default:               return "cool";
    }
}

String buildStatusJson() {
    const auto& st = LgAc::getState();
    JsonDocument doc;
    doc["power"]   = st.power ? "on" : "off";
    doc["mode"]    = modeToString(st.mode);
    doc["temp"]    = st.temp;
    doc["lastUpdatedAt"] = st.lastUpdatedAt;

    String body;
    serializeJson(doc, body);
    return body;
}

// /temp/24 형태에서 온도 추츨
uint8_t parseTempFromUrl(const String& url) {
    int lastSlash = url.lastIndexOf('/');
    if (lastSlash == -1 || lastSlash == url.length() - 1) {
        return 0;
    }
    String tempStr = url.substring(lastSlash + 1);
    return static_cast<uint8_t>(tempStr.toInt());
}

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
        LgAc::powerOn();
        request->send(200, "application/json", R"({"result":"ok","action":"power_on"})");
    });

    server.on("/power/off", HTTP_GET, [](AsyncWebServerRequest* request) {
        LgAc::powerOff();
        request->send(200, "application/json", R"({"result":"ok","action":"power_off"})");
    });

    // ----- Mode -----
    server.on("/mode/cool", HTTP_GET, [](AsyncWebServerRequest* request) {
        LgAc::setMode(LgAc::Mode::COOL);
        request->send(200, "application/json", R"({"result":"ok","action":"mode_cool"})");
    });

    server.on("/mode/dry", HTTP_GET, [](AsyncWebServerRequest* request) {
        LgAc::setMode(LgAc::Mode::DRY);
        request->send(200, "application/json", R"({"result":"ok","action":"mode_dry"})");
    });

    server.on("/mode/fan", HTTP_GET, [](AsyncWebServerRequest* request) {
        LgAc::setMode(LgAc::Mode::FAN);
        request->send(200, "application/json", R"({"result":"ok","action":"mode_fan"})");
    });

    server.on("/mode/auto", HTTP_GET, [](AsyncWebServerRequest* request) {
        LgAc::setMode(LgAc::Mode::AUTO);
        request->send(200, "application/json", R"({"result":"ok","action":"mode_auto"})");
    });

    // ----- Temperature -----
    server.on("/temp/*", HTTP_GET, [](AsyncWebServerRequest* request) {
        uint8_t temp = parseTempFromUrl(request->url());
        if (temp == 0) {
            request->send(400, "application/json", R"({"error":"invalid temperature path, use /temp/24"})");
            return;
        }
        LgAc::setTemp(temp);
        String response;
        {
            JsonDocument doc;
            doc["result"] = "ok";
            doc["action"] = "set_temp";
            doc["temp"] = temp;
            serializeJson(doc, response);
        }
        request->send(200, "application/json", response);
    });

    // ----- Status -----
    server.on("/status", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", buildStatusJson());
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
}

void loop() {
    // 개발 중 수신 테스트용 (필요 시 LgAc::enableReceiver(true) 호출)
    LgAc::handleReceiver();
    delay(1);
}
