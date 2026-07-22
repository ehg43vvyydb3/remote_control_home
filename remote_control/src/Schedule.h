#pragma once

#include <Arduino.h>

// ============================================================
// Schedule.h - 매일 반복 ON/OFF 스케줄 + 지속시간 타이머
// 스케줄은 NVS(Preferences)에 저장되어 재부팅 후에도 유지.
// 타이머는 일회성이라 RAM에만 둔다(재부팅 시 소멸).
// ============================================================

namespace Schedule {

struct DailyRule {
    bool enabled;
    uint8_t hour;    // 0-23 (KST)
    uint8_t minute;  // 0-59
};

struct TimerState {
    bool active;
    bool turnOnAtEnd;          // 만료 시 전원을 켤지(true)/끌지(false)
    unsigned long endAtMillis;
};

struct AutoOnRule {
    bool enabled;
    uint8_t thresholdC;  // 실내 온도가 이 값 이상이면 자동으로 켠다
};

void begin();
void loop();  // 매 loop()에서 호출 (1초 단위 내부 폴링)

// 매일 반복 스케줄 (type: "on" | "off")
bool setDaily(const String& type, uint8_t hour, uint8_t minute);
bool clearDaily(const String& type);
const DailyRule& getDaily(const String& type);

// 지속시간 타이머: 지금 전원 상태를 바꾸고 minutes 후 반대로 복귀
bool startTimer(bool powerNow, uint16_t minutes);
void cancelTimer();
const TimerState& getTimer();
uint32_t timerRemainingSec();

// 실내온도 기준 자동 켜기: RoomSensor 값이 thresholdC 이상으로 올라가면 냉방으로
// 자동 전원 ON (다시 기준 밑으로 내려가야 재무장, 그 사이엔 반복 발동 안 함).
bool setAutoOn(uint8_t thresholdC);
void clearAutoOn();
const AutoOnRule& getAutoOn();

bool timeSynced();

} // namespace Schedule
