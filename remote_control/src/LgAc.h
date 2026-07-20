#pragma once

#include <Arduino.h>

// ============================================================
// LgAc.h - LG 휘센 에어컨 IR 제어 래퍼
// IRremoteESP8266의 IRLgAc 사용, 안 맞으면 raw 코드 테이블로 대체
// ============================================================

namespace LgAc {

enum class Mode {
    COOL = 0,
    DRY,
    FAN,
    AUTO
};

// LOW/HIGH는 Arduino 매크로와 충돌하므로 WEAK/STRONG 사용
enum class Fan {
    WEAK = 0,   // 약
    MEDIUM,     // 중
    STRONG,     // 강
    AUTO        // 자동
};

struct State {
    bool  power;
    Mode  mode;
    Fan   fan;
    uint8_t temp;
    unsigned long lastUpdatedAt;
};

void begin();

void powerOn();
void powerOff();
void setMode(Mode mode);
void setTemp(uint8_t celsius);
void setFan(Fan fan);

const State& getState();

// 개발/디버깅용: 수신 모듈로 캡처한 raw data 출력
void enableReceiver(bool enable = true);
void handleReceiver();  // loop()에서 호출

} // namespace LgAc
