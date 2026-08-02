#pragma once

#include <Arduino.h>

// ============================================================
// Config.h - 하드웨어/소프트웨어 설정 (WiFi 자격증명은 secrets.h)
// DEVICE_BEDROOM 빌드 플래그(platformio.ini의 esp32-s3-bedroom 환경)로
// 거실/안방 두 기기를 같은 소스로 빌드한다. IDevice 추상화나 기기 레지스트리는
// 안 만든다 - 지금은 2대뿐이라 #if 분기 정도로 충분하다.
// ============================================================

#if defined(DEVICE_BEDROOM)
// ----- 안방 (ESP32-S3 SuperMini, IR 수신 모듈 없음: 온습도 센서 + IR 송신만) -----
constexpr uint8_t PIN_IR_TX = 4;   // IR 송신 모듈 (드라이버 내장)
constexpr uint8_t PIN_IR_RX = 5;   // 배선 안 함 - HAS_IR_RX=false라 실제로 안 씀
constexpr uint8_t PIN_DHT   = 6;   // DHT11 온습도 센서 (data)
constexpr bool        HAS_IR_RX = false;
constexpr const char* HOSTNAME = "esp32-ac-bedroom";
constexpr const char* MQTT_CMD_TOPIC    = "ac/lgac2/cmd";
constexpr const char* MQTT_STATUS_TOPIC = "ac/lgac2/status";
#else
// ----- 거실 (ESP32-S3, IR 수신 모듈 있음: 학습/캡처/디버깅용) -----
constexpr uint8_t PIN_IR_TX = 4;   // IR 송신 모듈 (드라이버 내장)
constexpr uint8_t PIN_IR_RX = 5;   // IR 수신 모듈 (학습/캡처용)
constexpr uint8_t PIN_DHT   = 6;   // DHT11 온습도 센서 (data)
constexpr bool        HAS_IR_RX = true;
constexpr const char* HOSTNAME = "esp32-ac";
constexpr const char* MQTT_CMD_TOPIC    = "ac/lgac1/cmd";
constexpr const char* MQTT_STATUS_TOPIC = "ac/lgac1/status";
#endif

// ----- Room sensor (DHT11) -----
constexpr uint32_t DHT_READ_INTERVAL_MS = 10000;  // DHT11은 1Hz 제한, 여유있게 10초

// ----- LG AC settings -----
constexpr uint8_t LG_AC_TEMP_MIN = 18;
constexpr uint8_t LG_AC_TEMP_MAX = 30;
constexpr uint8_t LG_AC_TEMP_DEFAULT = 24;

// ----- Blow-before-off (끌 때 20분 송풍 후 종료, 체크박스로 활성/비활성) -----
constexpr uint16_t BLOW_BEFORE_OFF_MINUTES = 20;

// ----- HTTP server -----
constexpr uint16_t HTTP_PORT = 80;

// ----- IR transmission options -----
constexpr uint8_t IR_REPEAT = 2;  // 동일 신호 반복 송신 횟수 (1 이상)

// ----- Time (NTP, 스케줄 기능용) -----
constexpr const char* NTP_SERVER = "pool.ntp.org";
constexpr long GMT_OFFSET_SEC = 9 * 3600;  // KST (UTC+9)

// ----- Cloud MQTT (원격 제어, plan.md 10장) -----
// 토픽은 기기별로 위에서 분기 (거실=lgac1, 안방=lgac2). WiFi/브로커 계정은
// secrets.h로 동일 - 같은 집 WiFi, 같은 브로커 계정을 쓰고 토픽으로만 구분한다.
constexpr uint16_t MQTT_PORT = 8883;  // TLS
constexpr uint32_t MQTT_RECONNECT_INTERVAL_MS = 5000;
