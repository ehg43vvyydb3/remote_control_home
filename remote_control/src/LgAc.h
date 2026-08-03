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
    AUTO,       // 자동
    JET         // 파워냉방(제트) 전용 - 일반 팬 단계로 지정 불가, powerCool()로만 진입
};

struct State {
    bool  power;
    Mode  mode;
    Fan   fan;
    uint8_t temp;
    // 상하/좌우바람(SwingV/SwingH)은 실측 결과 둘 다 토글 방식(상태를 직접
    // 지정 불가)이라, 이 값들은 우리가 토글을 보낸 횟수 기반의 "추정치"일 뿐
    // 실제 에어컨 상태를 읽어온 것이 아니다 (적외선은 단방향).
    bool  swingV;
    bool  swingH;
    unsigned long lastUpdatedAt;
};

void begin();

void powerOn();
void powerOff();
void setMode(Mode mode);
void setTemp(uint8_t celsius);
void setFan(Fan fan);
void toggleSwingV();
void toggleSwingH();
// 파워냉방(제트쿨): 상태 지정형이 아니라 리모컨 실측 raw 코드를 그대로 재전송하는
// 전용 커맨드 (2026-08-03 캡처, 6711A20070P 리모컨). 온도/팬을 개별 지정할 수 없다.
void powerCool();

const State& getState();

// 개발/디버깅용: 수신 모듈로 캡처한 raw data 출력
void enableReceiver(bool enable = true);
void handleReceiver();  // loop()에서 호출

} // namespace LgAc
