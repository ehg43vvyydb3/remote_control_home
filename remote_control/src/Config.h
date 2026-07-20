#pragma once

#include <Arduino.h>

// ============================================================
// Config.h - 하드웨어/소프트웨어 설정 (WiFi 자격증명은 secrets.h)
// ============================================================

// ----- Hardware pins -----
constexpr uint8_t PIN_IR_TX = 4;   // IR 송신 모듈 (드라이버 내장)
constexpr uint8_t PIN_IR_RX = 5;   // IR 수신 모듈 (학습/캡처용, 선택)
constexpr uint8_t PIN_DHT  = 6;    // DHT11 온습도 센서 (data)

// ----- Room sensor (DHT11) -----
constexpr uint32_t DHT_READ_INTERVAL_MS = 10000;  // DHT11은 1Hz 제한, 여유있게 10초

// ----- LG AC settings -----
constexpr uint8_t LG_AC_TEMP_MIN = 18;
constexpr uint8_t LG_AC_TEMP_MAX = 30;
constexpr uint8_t LG_AC_TEMP_DEFAULT = 24;

// ----- HTTP server -----
constexpr uint16_t HTTP_PORT = 80;

// ----- mDNS hostname (집 안 접근용) -----
constexpr const char* HOSTNAME = "esp32-ac";

// ----- IR transmission options -----
constexpr uint8_t IR_REPEAT = 2;  // 동일 신호 반복 송신 횟수 (1 이상)

// ----- Time (NTP, 스케줄 기능용) -----
constexpr const char* NTP_SERVER = "pool.ntp.org";
constexpr long GMT_OFFSET_SEC = 9 * 3600;  // KST (UTC+9)

// ----- Cloud MQTT (원격 제어, plan.md 10장) -----
// 기기 1대뿐이므로 device-id는 고정값으로 하드코딩 (레지스트리 불필요).
constexpr uint16_t MQTT_PORT = 8883;  // TLS
constexpr const char* MQTT_CMD_TOPIC    = "ac/lgac1/cmd";
constexpr const char* MQTT_STATUS_TOPIC = "ac/lgac1/status";
constexpr uint32_t MQTT_RECONNECT_INTERVAL_MS = 5000;
