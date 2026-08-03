#include "Commands.h"
#include "LgAc.h"
#include "Schedule.h"
#include "RoomSensor.h"

#include <ArduinoJson.h>

namespace Commands {

namespace {

String modeToString(LgAc::Mode mode) {
    switch (mode) {
        case LgAc::Mode::COOL: return "cool";
        case LgAc::Mode::DRY:  return "dry";
        case LgAc::Mode::FAN:  return "fan";
        case LgAc::Mode::AUTO: return "auto";
        default:               return "cool";
    }
}

String fanToString(LgAc::Fan fan) {
    switch (fan) {
        case LgAc::Fan::WEAK:   return "low";
        case LgAc::Fan::MEDIUM: return "mid";
        case LgAc::Fan::STRONG: return "high";
        case LgAc::Fan::AUTO:   return "auto";
        case LgAc::Fan::JET:    return "jet";
        default:                return "auto";
    }
}

String okJson(const char* action) {
    String out;
    JsonDocument doc;
    doc["result"] = "ok";
    doc["action"] = action;
    serializeJson(doc, out);
    return out;
}

String errJson(const char* message) {
    String out;
    JsonDocument doc;
    doc["error"] = message;
    serializeJson(doc, out);
    return out;
}

} // namespace

String statusJson() {
    const auto& st = LgAc::getState();
    JsonDocument doc;
    doc["power"] = st.power ? "on" : "off";
    doc["mode"]  = modeToString(st.mode);
    doc["fan"]   = fanToString(st.fan);
    doc["temp"]  = st.temp;
    doc["swingV"] = st.swingV ? "on" : "off";  // 토글 방식이라 추정치 (실제 상태 읽기 불가)
    doc["swingH"] = st.swingH ? "on" : "off";  // 토글 방식이라 추정치 (실제 상태 읽기 불가)
    doc["lastUpdatedAt"] = st.lastUpdatedAt;

    char buf[6];
    const auto& on = Schedule::getDaily("on");
    if (on.enabled) {
        snprintf(buf, sizeof(buf), "%02d:%02d", on.hour, on.minute);
        doc["schedOn"] = buf;
        if (on.tempC != 0) {
            doc["schedOnTemp"] = on.tempC;
        }
    }
    const auto& off = Schedule::getDaily("off");
    if (off.enabled) {
        snprintf(buf, sizeof(buf), "%02d:%02d", off.hour, off.minute);
        doc["schedOff"] = buf;
    }
    if (Schedule::getTimer().active) {
        doc["timerEndsIn"] = Schedule::timerRemainingSec();
        doc["timerAction"] = Schedule::getTimer().turnOnAtEnd ? "on" : "off";
    }

    doc["blowOffEnabled"] = Schedule::blowBeforeOffEnabled();
    if (Schedule::blowOffPending()) {
        doc["blowOffEndsIn"] = Schedule::blowOffRemainingSec();
    }

    JsonArray rulesArr = doc["rules"].to<JsonArray>();
    for (uint8_t i = 0; i < Schedule::MAX_RULES; ++i) {
        const Schedule::Rule* r = Schedule::getRule(i);
        if (!r) {
            continue;
        }
        JsonObject o = rulesArr.add<JsonObject>();
        o["id"] = i;
        o["action"] = r->action ? "on" : "off";
        if (r->action && r->targetTempC != 0) {
            o["onTemp"] = r->targetTempC;
        }
        if (r->useTemp) {
            o["tempDir"] = r->tempAbove ? "ge" : "le";
            o["temp"] = r->tempThresholdC;
        }
        if (r->useTime) {
            char tbuf[12];
            snprintf(tbuf, sizeof(tbuf), "%02d:%02d-%02d:%02d",
                     r->startHour, r->startMinute, r->endHour, r->endMinute);
            o["time"] = tbuf;
        }
        if (r->useTemp && r->useTime) {
            o["logic"] = r->useAnd ? "and" : "or";
        }
    }

    doc["timeSynced"] = Schedule::timeSynced();

    const auto& room = RoomSensor::get();
    if (room.valid) {
        doc["roomTemp"] = serialized(String(room.tempC, 1));
        doc["roomHum"]  = serialized(String(room.humidity, 0));
    }

    String body;
    serializeJson(doc, body);
    return body;
}

namespace {

// "HH:MM" -> hour/minute. 성공 시 true.
bool parseHhMm(const String& s, uint8_t& hour, uint8_t& minute) {
    if (s.length() != 5 || s.charAt(2) != ':') {
        return false;
    }
    hour = static_cast<uint8_t>(s.substring(0, 2).toInt());
    minute = static_cast<uint8_t>(s.substring(3).toInt());
    return true;
}

String executeSchedule(const String& rest) {
    // rest: "on/07:00" | "on/07:00/24" | "off/23:00" | "on/clear" | "off/clear"
    // 세번째 세그먼트(온도)는 "on"에서만 의미 있고 생략 가능(온도 변경 안 함).
    int slash = rest.indexOf('/');
    if (slash == -1) {
        return errJson("usage: sched/{on|off}/{HH:MM|clear}[/{temp}]");
    }
    String type = rest.substring(0, slash);
    String value = rest.substring(slash + 1);
    if (type != "on" && type != "off") {
        return errJson("schedule type must be on or off");
    }

    if (value == "clear") {
        Schedule::clearDaily(type);
        return okJson(("sched_" + type + "_clear").c_str());
    }

    String timeStr = value;
    uint8_t tempC = 0;
    int slash2 = value.indexOf('/');
    if (slash2 != -1) {
        timeStr = value.substring(0, slash2);
        tempC = static_cast<uint8_t>(value.substring(slash2 + 1).toInt());
    }

    uint8_t hour, minute;
    if (!parseHhMm(timeStr, hour, minute) || !Schedule::setDaily(type, hour, minute, tempC)) {
        return errJson("invalid time/temp, use HH:MM[/temp] (e.g. sched/on/07:00/24)");
    }
    return okJson(("sched_" + type + "_set").c_str());
}

String executeTimer(const String& rest) {
    // rest: "on/30" | "off/60" | "cancel"
    if (rest == "cancel") {
        Schedule::cancelTimer();
        return okJson("timer_cancel");
    }
    int slash = rest.indexOf('/');
    if (slash == -1) {
        return errJson("usage: timer/{on|off}/{minutes} or timer/cancel");
    }
    String type = rest.substring(0, slash);
    uint16_t minutes = static_cast<uint16_t>(rest.substring(slash + 1).toInt());
    if (type != "on" && type != "off") {
        return errJson("timer type must be on or off");
    }
    if (!Schedule::startTimer(type == "on", minutes)) {
        return errJson("invalid minutes (1-1440)");
    }
    return okJson(("timer_" + type + "_started").c_str());
}

// tempCond: "off" | "ge:{temp}" | "le:{temp}"
bool parseTempCond(const String& s, bool& useTemp, bool& tempAbove, uint8_t& thresholdC) {
    if (s == "off") {
        useTemp = false;
        return true;
    }
    int colon = s.indexOf(':');
    if (colon == -1) {
        return false;
    }
    String dir = s.substring(0, colon);
    if (dir == "ge") {
        tempAbove = true;
    } else if (dir == "le") {
        tempAbove = false;
    } else {
        return false;
    }
    thresholdC = static_cast<uint8_t>(s.substring(colon + 1).toInt());
    if (thresholdC == 0) {
        return false;
    }
    useTemp = true;
    return true;
}

// timeCond: "off" | "{HH:MM}-{HH:MM}"
bool parseTimeCond(const String& s, bool& useTime,
                    uint8_t& startHour, uint8_t& startMinute,
                    uint8_t& endHour, uint8_t& endMinute) {
    if (s == "off") {
        useTime = false;
        return true;
    }
    int dash = s.indexOf('-');
    if (dash == -1) {
        return false;
    }
    if (!parseHhMm(s.substring(0, dash), startHour, startMinute) ||
        !parseHhMm(s.substring(dash + 1), endHour, endMinute)) {
        return false;
    }
    useTime = true;
    return true;
}

// rest 형식:
//   "add/{on|on:temp|off}/{tempCond}/{timeCond}/{and|or}"
//   "edit/{id}/{on|on:temp|off}/{tempCond}/{timeCond}/{and|or}"
//   "remove/{id}"
// tempCond: "off" | "ge:28" | "le:22"   /   timeCond: "off" | "22:00-06:00"
// action "on:24" 처럼 콜론 뒤에 목표 온도를 붙이면 발동 시 setTemp도 같이 호출됨(생략 시 온도 변경 안 함).
String executeRule(const String& rest) {
    const char* usage = "usage: rule/add/on/ge:28/off/and or rule/add/on:24/off/22:00-06:00/and";

    int slash1 = rest.indexOf('/');
    String verb = (slash1 == -1) ? rest : rest.substring(0, slash1);
    String rem = (slash1 == -1) ? String() : rest.substring(slash1 + 1);

    if (verb == "remove") {
        uint8_t id = static_cast<uint8_t>(rem.toInt());
        if (!Schedule::removeRule(id)) {
            return errJson("invalid rule id");
        }
        return okJson("rule_remove");
    }

    bool isEdit = (verb == "edit");
    if (verb != "add" && !isEdit) {
        return errJson(usage);
    }

    uint8_t id = 0;
    if (isEdit) {
        int s = rem.indexOf('/');
        if (s == -1) {
            return errJson(usage);
        }
        id = static_cast<uint8_t>(rem.substring(0, s).toInt());
        rem = rem.substring(s + 1);
    }

    // rem: "{on|off}/{tempCond}/{timeCond}/{and|or}"
    int p1 = rem.indexOf('/');
    if (p1 == -1) {
        return errJson(usage);
    }
    String actionStr = rem.substring(0, p1);
    String after1 = rem.substring(p1 + 1);

    int p2 = after1.indexOf('/');
    if (p2 == -1) {
        return errJson(usage);
    }
    String tempStr = after1.substring(0, p2);
    String after2 = after1.substring(p2 + 1);

    int p3 = after2.indexOf('/');
    if (p3 == -1) {
        return errJson(usage);
    }
    String timeStr = after2.substring(0, p3);
    String logicStr = after2.substring(p3 + 1);

    bool action;
    uint8_t targetTempC = 0;
    if (actionStr == "on") {
        action = true;
    } else if (actionStr.startsWith("on:")) {
        action = true;
        targetTempC = static_cast<uint8_t>(actionStr.substring(3).toInt());
    } else if (actionStr == "off") {
        action = false;
    } else {
        return errJson("action must be 'on', 'on:{temp}', or 'off'");
    }

    bool useTemp = false, tempAbove = false;
    uint8_t tempThresholdC = 0;
    if (!parseTempCond(tempStr, useTemp, tempAbove, tempThresholdC)) {
        return errJson("invalid temp condition, use ge:28 / le:22 / off");
    }

    bool useTime = false;
    uint8_t startHour = 0, startMinute = 0, endHour = 0, endMinute = 0;
    if (!parseTimeCond(timeStr, useTime, startHour, startMinute, endHour, endMinute)) {
        return errJson("invalid time condition, use HH:MM-HH:MM or off");
    }

    bool useAnd;
    if (logicStr == "and") {
        useAnd = true;
    } else if (logicStr == "or") {
        useAnd = false;
    } else {
        return errJson("logic must be 'and' or 'or'");
    }

    if (isEdit) {
        if (!Schedule::editRule(id, action, useTemp, tempAbove, tempThresholdC,
                                 useTime, startHour, startMinute, endHour, endMinute, useAnd, targetTempC)) {
            return errJson("invalid rule id or parameters");
        }
        return okJson("rule_edit");
    }

    int newId = Schedule::addRule(action, useTemp, tempAbove, tempThresholdC,
                                   useTime, startHour, startMinute, endHour, endMinute, useAnd, targetTempC);
    if (newId < 0) {
        return errJson("rule slots full (max 8) or invalid parameters");
    }
    String out;
    JsonDocument doc;
    doc["result"] = "ok";
    doc["action"] = "rule_add";
    doc["id"] = newId;
    serializeJson(doc, out);
    return out;
}

} // namespace

String execute(const String& cmd) {
    // 에어컨이 꺼진 상태에서 동작(모드/온도/팬/스윙/파워냉방) 커맨드가 오면, 그
    // 커맨드의 IR 프레임만으로는 실제 유닛이 안 켜지는 경우가 있어(파워냉방 raw
    // 프레임 실측) 먼저 일반 전원ON 신호를 보낸 뒤 원래 커맨드를 이어서 처리한다.
    // 전원/스케줄/타이머/규칙/blowoff 커맨드는 전원을 직접 다루므로 대상에서 뺀다.
    bool isOperationCmd = cmd.startsWith("mode/") || cmd.startsWith("temp/") ||
                           cmd.startsWith("fan/") || cmd.startsWith("swing/") ||
                           cmd == "powercool";
    if (isOperationCmd && !LgAc::getState().power) {
        LgAc::powerOn();
    }

    if (cmd == "power/on") {
        Schedule::requestPowerOn();
        return okJson("power_on");
    }
    if (cmd == "power/off") {
        Schedule::requestPowerOff();
        return okJson("power_off");
    }
    if (cmd == "blowoff/enable") {
        Schedule::setBlowBeforeOff(true);
        return okJson("blowoff_enable");
    }
    if (cmd == "blowoff/disable") {
        Schedule::setBlowBeforeOff(false);
        return okJson("blowoff_disable");
    }
    if (cmd == "blowoff/cancel") {
        Schedule::cancelBlowOff();
        return okJson("blowoff_cancel");
    }
    if (cmd == "mode/cool") {
        LgAc::setMode(LgAc::Mode::COOL);
        return okJson("mode_cool");
    }
    if (cmd == "mode/dry") {
        LgAc::setMode(LgAc::Mode::DRY);
        return okJson("mode_dry");
    }
    if (cmd == "mode/fan") {
        LgAc::setMode(LgAc::Mode::FAN);
        return okJson("mode_fan");
    }
    if (cmd == "mode/auto") {
        LgAc::setMode(LgAc::Mode::AUTO);
        return okJson("mode_auto");
    }
    if (cmd.startsWith("temp/")) {
        uint8_t temp = static_cast<uint8_t>(cmd.substring(5).toInt());
        if (temp == 0) {
            return errJson("invalid temperature, use temp/24");
        }
        LgAc::setTemp(temp);
        String out;
        JsonDocument doc;
        doc["result"] = "ok";
        doc["action"] = "set_temp";
        doc["temp"] = temp;
        serializeJson(doc, out);
        return out;
    }
    if (cmd == "fan/low") {
        LgAc::setFan(LgAc::Fan::WEAK);
        return okJson("fan_low");
    }
    if (cmd == "fan/mid") {
        LgAc::setFan(LgAc::Fan::MEDIUM);
        return okJson("fan_mid");
    }
    if (cmd == "fan/high") {
        LgAc::setFan(LgAc::Fan::STRONG);
        return okJson("fan_high");
    }
    if (cmd == "fan/auto") {
        LgAc::setFan(LgAc::Fan::AUTO);
        return okJson("fan_auto");
    }
    if (cmd == "powercool") {
        LgAc::powerCool();
        return okJson("powercool");
    }
    if (cmd == "swing/v/toggle") {
        LgAc::toggleSwingV();
        return okJson("swing_v_toggle");
    }
    if (cmd == "swing/h/toggle") {
        LgAc::toggleSwingH();
        return okJson("swing_h_toggle");
    }
    if (cmd.startsWith("sched/")) {
        return executeSchedule(cmd.substring(6));
    }
    if (cmd.startsWith("timer/")) {
        return executeTimer(cmd.substring(6));
    }
    if (cmd.startsWith("rule/")) {
        return executeRule(cmd.substring(5));
    }
    if (cmd == "status") {
        return statusJson();
    }
    return errJson("unknown command");
}

} // namespace Commands
