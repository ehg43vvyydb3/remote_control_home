#pragma once

#include <Arduino.h>

// ============================================================
// Schedule.h - 매일 반복 ON/OFF 스케줄 + 지속시간 타이머 + 조건부 규칙(Rule)
// 스케줄/규칙은 NVS(Preferences)에 저장되어 재부팅 후에도 유지.
// 타이머는 일회성이라 RAM에만 둔다(재부팅 시 소멸).
// ============================================================

namespace Schedule {

constexpr uint8_t MAX_RULES = 8;

struct DailyRule {
    bool enabled;
    uint8_t hour;    // 0-23 (KST)
    uint8_t minute;  // 0-59
    uint8_t tempC;   // 0=미설정(온도 변경 안 함). "on" 타입에서만 의미 있음.
};

struct TimerState {
    bool active;
    bool turnOnAtEnd;          // 만료 시 전원을 켤지(true)/끌지(false)
    unsigned long endAtMillis;
};

// 실내온도 조건 + 시간대 조건을 조합해 전원 on/off를 트리거하는 규칙.
// useTemp/useTime 각각 독립적으로 켜고 끌 수 있다. 둘 다 켜져 있을 때만 useAnd가
// 의미를 가지며(AND: 둘 다 만족해야 발동 / OR: 하나만 만족해도 발동), 하나만
// 켜져 있으면 그 조건 하나로만 판단한다(둘 다 꺼져 있으면 절대 발동 안 함).
// 조건이 참이 되는 순간 1회 발동하고, 다시 거짓이 되어야 재무장한다(래치).
// 단, 재발동 시점에 에어컨이 이미 목표 전원 상태면 실제 IR 전송은 생략한다
// (인버터가 자체적으로 온도 유지 - 임계값 근처를 들락거릴 때마다 재전송하면
// 취침시간대 규칙에서 불필요한 삐 소리만 반복됨).
struct Rule {
    bool valid;              // false면 빈 슬롯(사용 안 함)
    bool action;              // true = 전원 ON, false = 전원 OFF
    bool useTemp;
    bool tempAbove;            // true: 온도 >= thresholdC / false: 온도 <= thresholdC
    uint8_t tempThresholdC;
    bool useTime;
    uint8_t startHour, startMinute, endHour, endMinute;
    bool useAnd;               // true=AND, false=OR (useTemp && useTime일 때만 의미 있음)
    uint8_t targetTempC;       // 0=미설정(온도 변경 안 함). action==true(켜기)일 때만 사용.
};

void begin();
void loop();  // 매 loop()에서 호출 (1초 단위 내부 폴링)

// 전원 on/off 진입점 - 수동 명령(Commands)/매일 스케줄/타이머/규칙, 모든 트리거가
// 반드시 이걸 거쳐야 blowBeforeOff 설정이 일관되게 적용된다.
// LgAc::powerOn()/powerOff()를 직접 호출하지 말 것.
void requestPowerOn();
void requestPowerOff();

// 끌 때 20분 송풍 후 종료 (분은 Config.h의 BLOW_BEFORE_OFF_MINUTES). 체크박스 토글용.
// NVS에 저장되어 재부팅 후에도 유지. 대기 중(송풍 단계) 여부와 남은 시간도 조회 가능.
bool setBlowBeforeOff(bool enabled);
bool blowBeforeOffEnabled();
bool blowOffPending();
uint32_t blowOffRemainingSec();
// 대기 중인 송풍 후 종료를 취소한다 (전원/모드는 그대로 유지 - cancelTimer()와 동일한
// 성격: 예정된 동작만 멈추고 현재 상태는 건드리지 않는다).
void cancelBlowOff();

// 매일 반복 스케줄 (type: "on" | "off"). tempC는 "on"에서만 의미 있음(0=온도 변경 안 함).
bool setDaily(const String& type, uint8_t hour, uint8_t minute, uint8_t tempC = 0);
bool clearDaily(const String& type);
const DailyRule& getDaily(const String& type);

// 지속시간 타이머: 지금 전원 상태를 바꾸고 minutes 후 반대로 복귀
bool startTimer(bool powerNow, uint16_t minutes);
void cancelTimer();
const TimerState& getTimer();
uint32_t timerRemainingSec();

// 조건부 규칙(Rule): 여러 개를 동시에 등록해둘 수 있다(최대 MAX_RULES개).
// addRule은 성공 시 새 규칙의 id(0..MAX_RULES-1)를, 슬롯이 가득 찼거나 파라미터가
// 잘못됐으면 -1을 반환한다. useTemp/useTime 중 최소 하나는 true여야 한다.
// targetTempC: action==true(켜기)일 때 같이 적용할 목표 온도 (0=온도 변경 안 함).
int addRule(bool action, bool useTemp, bool tempAbove, uint8_t tempThresholdC,
            bool useTime, uint8_t startHour, uint8_t startMinute,
            uint8_t endHour, uint8_t endMinute, bool useAnd, uint8_t targetTempC = 0);
bool editRule(uint8_t id, bool action, bool useTemp, bool tempAbove, uint8_t tempThresholdC,
              bool useTime, uint8_t startHour, uint8_t startMinute,
              uint8_t endHour, uint8_t endMinute, bool useAnd, uint8_t targetTempC = 0);
bool removeRule(uint8_t id);
// id가 범위를 벗어나거나 빈 슬롯이면 nullptr.
const Rule* getRule(uint8_t id);

bool timeSynced();

} // namespace Schedule
