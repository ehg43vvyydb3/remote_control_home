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

struct State {
    bool  power;
    Mode  mode;
    uint8_t temp;
    unsigned long lastUpdatedAt;
};

void begin();

void powerOn();
void powerOff();
void setMode(Mode mode);
void setTemp(uint8_t celsius);

const State& getState();

// 개발/디버깅용: 수신 모듈로 캡처한 raw data 출력
void enableReceiver(bool enable = true);
void handleReceiver();  // loop()에서 호출

} // namespace LgAc
