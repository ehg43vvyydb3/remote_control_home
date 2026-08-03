#include "Schedule.h"
#include "Config.h"
#include "LgAc.h"
#include "RoomSensor.h"

#include <Preferences.h>
#include <time.h>

namespace Schedule {

namespace {

Preferences prefs;

DailyRule dailyOn{false, 0, 0, 0};
DailyRule dailyOff{false, 0, 0, 0};
TimerState timer{false, false, 0};

bool blowOffEnabled = false;
struct BlowOffState {
    bool pending;
    unsigned long endAtMillis;
};
BlowOffState blowOff{false, 0};

Rule rules[MAX_RULES];
bool ruleFired[MAX_RULES] = {false};  // 조건이 참인 동안 한 번만 발동시키는 래치 (재부팅 시 소멸, 저장 안 함)

int lastFiredMinuteOn = -1;   // 같은 분에 중복 발동 방지 (day*1440+minute)
int lastFiredMinuteOff = -1;
unsigned long lastCheckMillis = 0;

// 전원 on/off 실제 처리 - checkDaily/checkTimer/checkRules/startTimer가 전부 이걸 거친다.
// (Schedule::requestPowerOn/Off는 이 함수들을 그대로 노출하는 얇은 wrapper.)
void doPowerOn() {
    blowOff.pending = false;  // 꺼지는 중이었더라도 다시 켜면 예약된 off는 취소
    if (LgAc::getState().mode != LgAc::Mode::COOL) {
        // 모드가 자동/제습/송풍으로 남아있으면 안 시원해질 수 있어 냉방 강제.
        // blow-before-off 직후엔 항상 FAN으로 남아있으므로 특히 여기서 필요하다.
        LgAc::setMode(LgAc::Mode::COOL);
    }
    LgAc::powerOn();
}

void doPowerOff() {
    if (blowOff.pending) {
        return;  // 이미 송풍 후 종료 대기 중 - 중복 off 요청은 무시
    }
    if (!blowOffEnabled || !LgAc::getState().power) {
        LgAc::powerOff();
        return;
    }
    Serial.printf("[Schedule] Blow-before-off: FAN mode now, power OFF in %u min\n", BLOW_BEFORE_OFF_MINUTES);
    LgAc::setMode(LgAc::Mode::FAN);
    blowOff.pending = true;
    blowOff.endAtMillis = millis() + (unsigned long)BLOW_BEFORE_OFF_MINUTES * 60000UL;
}

void checkBlowOff() {
    if (!blowOff.pending) {
        return;
    }
    if ((long)(millis() - blowOff.endAtMillis) >= 0) {
        blowOff.pending = false;
        Serial.println("[Schedule] Blow-before-off finished -> power OFF");
        LgAc::powerOff();  // doPowerOff()가 아니라 직접 호출 (재무장 방지)
    }
}

void saveDaily() {
    prefs.putBool("on_en", dailyOn.enabled);
    prefs.putUChar("on_h", dailyOn.hour);
    prefs.putUChar("on_m", dailyOn.minute);
    prefs.putUChar("on_temp", dailyOn.tempC);
    prefs.putBool("off_en", dailyOff.enabled);
    prefs.putUChar("off_h", dailyOff.hour);
    prefs.putUChar("off_m", dailyOff.minute);
}

void saveRules() {
    prefs.putBytes("rules", rules, sizeof(rules));
}

void load() {
    dailyOn.enabled = prefs.getBool("on_en", false);
    dailyOn.hour    = prefs.getUChar("on_h", 0);
    dailyOn.minute  = prefs.getUChar("on_m", 0);
    dailyOn.tempC   = prefs.getUChar("on_temp", 0);
    dailyOff.enabled = prefs.getBool("off_en", false);
    dailyOff.hour    = prefs.getUChar("off_h", 0);
    dailyOff.minute  = prefs.getUChar("off_m", 0);

    blowOffEnabled = prefs.getBool("blowoff_en", false);

    for (auto& r : rules) {
        r.valid = false;
    }
    if (prefs.getBytesLength("rules") == sizeof(rules)) {
        prefs.getBytes("rules", rules, sizeof(rules));
    }
}

void checkDaily(const struct tm& now) {
    // yday를 섞어 "오늘 이 분에 이미 발동했는지"를 추적
    int nowKey = now.tm_yday * 1440 + now.tm_hour * 60 + now.tm_min;

    if (dailyOn.enabled &&
        now.tm_hour == dailyOn.hour && now.tm_min == dailyOn.minute &&
        lastFiredMinuteOn != nowKey) {
        lastFiredMinuteOn = nowKey;
        if (dailyOn.tempC != 0) {
            Serial.printf("[Schedule] Daily ON fired (%02d:%02d), temp=%d\n", dailyOn.hour, dailyOn.minute, dailyOn.tempC);
            LgAc::setTemp(dailyOn.tempC);  // setTemp 내부에서 모드도 냉방으로 강제
        } else {
            Serial.printf("[Schedule] Daily ON fired (%02d:%02d)\n", dailyOn.hour, dailyOn.minute);
        }
        doPowerOn();
    }

    if (dailyOff.enabled &&
        now.tm_hour == dailyOff.hour && now.tm_min == dailyOff.minute &&
        lastFiredMinuteOff != nowKey) {
        lastFiredMinuteOff = nowKey;
        Serial.printf("[Schedule] Daily OFF fired (%02d:%02d)\n", dailyOff.hour, dailyOff.minute);
        doPowerOff();
    }
}

void checkTimer() {
    if (!timer.active) {
        return;
    }
    if ((long)(millis() - timer.endAtMillis) >= 0) {
        timer.active = false;
        Serial.printf("[Schedule] Timer expired -> power %s\n", timer.turnOnAtEnd ? "ON" : "OFF");
        if (timer.turnOnAtEnd) {
            doPowerOn();
        } else {
            doPowerOff();
        }
    }
}

// 시간대(HH:MM~HH:MM) 안에 지금 시각이 포함되는지. end가 start보다 이르면 자정을
// 넘기는 구간으로 취급한다(예: 22:00-06:00).
bool inTimeWindow(int nowHour, int nowMinute,
                   uint8_t startHour, uint8_t startMinute,
                   uint8_t endHour, uint8_t endMinute) {
    int nowMin = nowHour * 60 + nowMinute;
    int startMin = startHour * 60 + startMinute;
    int endMin = endHour * 60 + endMinute;
    if (startMin <= endMin) {
        return nowMin >= startMin && nowMin < endMin;
    }
    return nowMin >= startMin || nowMin < endMin;
}

void checkRules(bool timeKnown, const struct tm& now) {
    const auto& room = RoomSensor::get();
    for (uint8_t i = 0; i < MAX_RULES; ++i) {
        const Rule& r = rules[i];
        if (!r.valid) {
            ruleFired[i] = false;
            continue;
        }

        bool tempCond = r.useTemp && room.valid &&
            (r.tempAbove ? (room.tempC >= r.tempThresholdC) : (room.tempC <= r.tempThresholdC));
        bool timeCond = r.useTime && timeKnown &&
            inTimeWindow(now.tm_hour, now.tm_min, r.startHour, r.startMinute, r.endHour, r.endMinute);

        bool conditionMet;
        if (r.useTemp && r.useTime) {
            conditionMet = r.useAnd ? (tempCond && timeCond) : (tempCond || timeCond);
        } else if (r.useTemp) {
            conditionMet = tempCond;
        } else {
            conditionMet = timeCond;  // useTime뿐이거나(정상) 둘 다 꺼져있으면(비정상, validate에서 막힘) false
        }

        if (conditionMet) {
            if (!ruleFired[i]) {
                ruleFired[i] = true;
                if (LgAc::getState().power == r.action) {
                    // 이미 목표 전원 상태 - 인버터가 자체적으로 온도를 유지하므로
                    // 재전송 불필요. 안 하면 온도가 임계값 근처를 들락거릴 때마다
                    // IR을 다시 쏴서 취침시간대 규칙에서 삐 소리가 반복됐다(2026-07-25).
                    continue;
                }
                Serial.printf("[Schedule] Rule %u fired -> power %s\n", i, r.action ? "ON" : "OFF");
                if (r.action) {
                    if (r.targetTempC != 0) {
                        LgAc::setTemp(r.targetTempC);  // setTemp 내부에서 모드도 냉방으로 강제
                    }
                    // 온도 미지정이면 doPowerOn()이 냉방을 강제한다.
                    doPowerOn();
                } else {
                    doPowerOff();
                }
            }
        } else {
            ruleFired[i] = false;  // 조건이 거짓이 되면 재무장
        }
    }
}

bool validateRuleParams(bool useTemp, uint8_t tempThresholdC,
                         bool useTime, uint8_t startHour, uint8_t startMinute,
                         uint8_t endHour, uint8_t endMinute, uint8_t targetTempC) {
    if (!useTemp && !useTime) {
        return false;  // 조건이 하나도 없으면 절대 발동 안 하는 무의미한 규칙
    }
    if (useTemp && (tempThresholdC < 10 || tempThresholdC > 45)) {
        return false;
    }
    if (useTime && (startHour > 23 || startMinute > 59 || endHour > 23 || endMinute > 59)) {
        return false;
    }
    if (targetTempC != 0 && (targetTempC < LG_AC_TEMP_MIN || targetTempC > LG_AC_TEMP_MAX)) {
        return false;
    }
    return true;
}

} // namespace

void begin() {
    prefs.begin("schedule", false);
    load();
    configTime(GMT_OFFSET_SEC, 0, NTP_SERVER);
    Serial.println("[Schedule] Initialized (NTP sync requested)");
}

void loop() {
    unsigned long nowMs = millis();
    if (nowMs - lastCheckMillis < 1000) {
        return;
    }
    lastCheckMillis = nowMs;

    checkTimer();
    checkBlowOff();

    struct tm now;
    bool timeKnown = getLocalTime(&now, 0);
    checkRules(timeKnown, now);
    if (timeKnown) {
        checkDaily(now);
    }
}

bool setDaily(const String& type, uint8_t hour, uint8_t minute, uint8_t tempC) {
    if (hour > 23 || minute > 59) {
        return false;
    }
    if (tempC != 0 && (tempC < LG_AC_TEMP_MIN || tempC > LG_AC_TEMP_MAX)) {
        return false;
    }
    if (type == "on") {
        dailyOn = {true, hour, minute, tempC};
    } else if (type == "off") {
        dailyOff = {true, hour, minute, 0};
    } else {
        return false;
    }
    saveDaily();
    return true;
}

bool clearDaily(const String& type) {
    if (type == "on") {
        dailyOn.enabled = false;
    } else if (type == "off") {
        dailyOff.enabled = false;
    } else {
        return false;
    }
    saveDaily();
    return true;
}

const DailyRule& getDaily(const String& type) {
    return (type == "on") ? dailyOn : dailyOff;
}

bool startTimer(bool powerNow, uint16_t minutes) {
    if (minutes == 0 || minutes > 24 * 60) {
        return false;
    }
    if (powerNow) {
        doPowerOn();
    } else {
        doPowerOff();
    }
    timer.active = true;
    timer.turnOnAtEnd = !powerNow;
    timer.endAtMillis = millis() + (unsigned long)minutes * 60000UL;
    Serial.printf("[Schedule] Timer started: power %s now, %s in %u min\n",
                  powerNow ? "ON" : "OFF", powerNow ? "OFF" : "ON", minutes);
    return true;
}

void cancelTimer() {
    timer.active = false;
    Serial.println("[Schedule] Timer cancelled");
}

const TimerState& getTimer() {
    return timer;
}

uint32_t timerRemainingSec() {
    if (!timer.active) {
        return 0;
    }
    long diff = (long)(timer.endAtMillis - millis());
    return diff > 0 ? diff / 1000 : 0;
}

int addRule(bool action, bool useTemp, bool tempAbove, uint8_t tempThresholdC,
            bool useTime, uint8_t startHour, uint8_t startMinute,
            uint8_t endHour, uint8_t endMinute, bool useAnd, uint8_t targetTempC) {
    if (!validateRuleParams(useTemp, tempThresholdC, useTime, startHour, startMinute, endHour, endMinute, targetTempC)) {
        return -1;
    }
    for (uint8_t i = 0; i < MAX_RULES; ++i) {
        if (!rules[i].valid) {
            rules[i] = {true, action, useTemp, tempAbove, tempThresholdC,
                        useTime, startHour, startMinute, endHour, endMinute, useAnd,
                        action ? targetTempC : (uint8_t)0};
            ruleFired[i] = false;
            saveRules();
            return i;
        }
    }
    return -1;  // 슬롯 가득 참
}

bool editRule(uint8_t id, bool action, bool useTemp, bool tempAbove, uint8_t tempThresholdC,
              bool useTime, uint8_t startHour, uint8_t startMinute,
              uint8_t endHour, uint8_t endMinute, bool useAnd, uint8_t targetTempC) {
    if (id >= MAX_RULES || !rules[id].valid) {
        return false;
    }
    if (!validateRuleParams(useTemp, tempThresholdC, useTime, startHour, startMinute, endHour, endMinute, targetTempC)) {
        return false;
    }
    rules[id] = {true, action, useTemp, tempAbove, tempThresholdC,
                 useTime, startHour, startMinute, endHour, endMinute, useAnd,
                 action ? targetTempC : (uint8_t)0};
    ruleFired[id] = false;
    saveRules();
    return true;
}

bool removeRule(uint8_t id) {
    if (id >= MAX_RULES || !rules[id].valid) {
        return false;
    }
    rules[id].valid = false;
    ruleFired[id] = false;
    saveRules();
    return true;
}

const Rule* getRule(uint8_t id) {
    if (id >= MAX_RULES || !rules[id].valid) {
        return nullptr;
    }
    return &rules[id];
}

bool timeSynced() {
    struct tm now;
    return getLocalTime(&now, 0);
}

void requestPowerOn() {
    doPowerOn();
}

void requestPowerOff() {
    doPowerOff();
}

bool setBlowBeforeOff(bool enabled) {
    blowOffEnabled = enabled;
    prefs.putBool("blowoff_en", enabled);
    return true;
}

bool blowBeforeOffEnabled() {
    return blowOffEnabled;
}

bool blowOffPending() {
    return blowOff.pending;
}

uint32_t blowOffRemainingSec() {
    if (!blowOff.pending) {
        return 0;
    }
    long diff = (long)(blowOff.endAtMillis - millis());
    return diff > 0 ? diff / 1000 : 0;
}

void cancelBlowOff() {
    if (!blowOff.pending) {
        return;
    }
    blowOff.pending = false;
    Serial.println("[Schedule] Blow-before-off cancelled (power stays as-is)");
}

} // namespace Schedule
