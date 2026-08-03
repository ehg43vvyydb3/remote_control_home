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

// setupWiFi()는 부팅 시 1회만 붙는다 - 이후 끊기면(공유기 재부팅 등) 아무도 다시
// 안 붙여줘서 방치된 보드가 영영 오프라인으로 남을 수 있다. loop()에서 주기적으로
// 감지해 재연결을 시도하고, 그래도 오래 안 붙으면 최후 수단으로 재부팅한다.
void checkWiFi() {
    static unsigned long disconnectedSince = 0;
    static unsigned long lastReconnectAttempt = 0;
    static bool wasConnected = true;

    if (WiFi.status() == WL_CONNECTED) {
        wasConnected = true;
        return;
    }

    unsigned long now = millis();
    if (wasConnected) {
        wasConnected = false;
        disconnectedSince = now;
        Serial.println("[WiFi] Disconnected");
    }

    if (now - lastReconnectAttempt > WIFI_RECONNECT_INTERVAL_MS) {
        lastReconnectAttempt = now;
        Serial.println("[WiFi] Reconnect attempt...");
        WiFi.reconnect();
    }

    if ((long)(now - disconnectedSince) > (long)WIFI_RESTART_AFTER_MS) {
        Serial.println("[WiFi] Disconnected too long, restarting...");
        ESP.restart();
    }
}

// 장시간 가동 중 힙 파편화로 TLS 핸드셰이크 등 큰 할당이 실패하기 시작하면 증상이
// 들쭉날쭉해서 진단이 어렵다. 크래시로 이어지기 전에 여유 힙이 임계치 아래로
// 떨어지면 선제적으로 재부팅해 깨끗한 상태로 되돌린다.
void checkHeap() {
    static unsigned long lastCheck = 0;
    unsigned long now = millis();
    if (now - lastCheck < HEAP_CHECK_INTERVAL_MS) {
        return;
    }
    lastCheck = now;

    uint32_t freeHeap = ESP.getFreeHeap();
    if (freeHeap < HEAP_CRITICAL_FREE_BYTES) {
        Serial.printf("[Heap] Critically low (%u bytes free), restarting...\n", freeHeap);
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

    // ----- Power Cool (파워냉방/제트쿨, 리모컨 raw 캡처 재전송) -----
    server.on("/powercool", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", Commands::execute("powercool"));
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

    // 거실(HAS_IR_RX=true)만 수신 모듈이 배선돼 있지만, 평소엔 꺼둔다. 상시 켜두면
    // 주변 잡음/타 리모컨 신호까지 잡아서 loop()가 블로킹되고 그 사이 MQTT 명령이
    // 지연/유실됐다(2026-08-03 실측: 거실 보드 "가끔 반응 없음"의 원인). IR 캡처/
    // 디버깅이 필요할 때만 아래를 HAS_IR_RX로 바꿔 임시로 켤 것.
    LgAc::enableReceiver(false);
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
    checkWiFi();
    checkHeap();
    delay(1);
}
