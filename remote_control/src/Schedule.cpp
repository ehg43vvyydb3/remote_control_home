#include "Schedule.h"
#include "Config.h"
#include "LgAc.h"

#include <Preferences.h>
#include <time.h>

namespace Schedule {

namespace {

Preferences prefs;

DailyRule dailyOn{false, 0, 0};
DailyRule dailyOff{false, 0, 0};
TimerState timer{false, false, 0};

int lastFiredMinuteOn = -1;   // 같은 분에 중복 발동 방지 (day*1440+minute)
int lastFiredMinuteOff = -1;
unsigned long lastCheckMillis = 0;

void save() {
    prefs.putBool("on_en", dailyOn.enabled);
    prefs.putUChar("on_h", dailyOn.hour);
    prefs.putUChar("on_m", dailyOn.minute);
    prefs.putBool("off_en", dailyOff.enabled);
    prefs.putUChar("off_h", dailyOff.hour);
    prefs.putUChar("off_m", dailyOff.minute);
}

void load() {
    dailyOn.enabled = prefs.getBool("on_en", false);
    dailyOn.hour    = prefs.getUChar("on_h", 0);
    dailyOn.minute  = prefs.getUChar("on_m", 0);
    dailyOff.enabled = prefs.getBool("off_en", false);
    dailyOff.hour    = prefs.getUChar("off_h", 0);
    dailyOff.minute  = prefs.getUChar("off_m", 0);
}

void checkDaily(const struct tm& now) {
    // yday를 섞어 "오늘 이 분에 이미 발동했는지"를 추적
    int nowKey = now.tm_yday * 1440 + now.tm_hour * 60 + now.tm_min;

    if (dailyOn.enabled &&
        now.tm_hour == dailyOn.hour && now.tm_min == dailyOn.minute &&
        lastFiredMinuteOn != nowKey) {
        lastFiredMinuteOn = nowKey;
        Serial.printf("[Schedule] Daily ON fired (%02d:%02d)\n", dailyOn.hour, dailyOn.minute);
        LgAc::powerOn();
    }

    if (dailyOff.enabled &&
        now.tm_hour == dailyOff.hour && now.tm_min == dailyOff.minute &&
        lastFiredMinuteOff != nowKey) {
        lastFiredMinuteOff = nowKey;
        Serial.printf("[Schedule] Daily OFF fired (%02d:%02d)\n", dailyOff.hour, dailyOff.minute);
        LgAc::powerOff();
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
            LgAc::powerOn();
        } else {
            LgAc::powerOff();
        }
    }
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

    struct tm now;
    if (getLocalTime(&now, 0)) {
        checkDaily(now);
    }
}

bool setDaily(const String& type, uint8_t hour, uint8_t minute) {
    if (hour > 23 || minute > 59) {
        return false;
    }
    if (type == "on") {
        dailyOn = {true, hour, minute};
    } else if (type == "off") {
        dailyOff = {true, hour, minute};
    } else {
        return false;
    }
    save();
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
    save();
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
        LgAc::powerOn();
    } else {
        LgAc::powerOff();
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

bool timeSynced() {
    struct tm now;
    return getLocalTime(&now, 0);
}

} // namespace Schedule
