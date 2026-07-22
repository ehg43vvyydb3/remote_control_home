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
    const auto& autoOn = Schedule::getAutoOn();
    if (autoOn.enabled) {
        doc["autoOnTemp"] = autoOn.thresholdC;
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
    // rest: "on/07:00" | "off/23:00" | "on/clear" | "off/clear"
    int slash = rest.indexOf('/');
    if (slash == -1) {
        return errJson("usage: sched/{on|off}/{HH:MM|clear}");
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

    uint8_t hour, minute;
    if (!parseHhMm(value, hour, minute) || !Schedule::setDaily(type, hour, minute)) {
        return errJson("invalid time, use HH:MM (e.g. sched/on/07:00)");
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

String executeAutoOn(const String& rest) {
    // rest: "{temp}" | "clear"
    if (rest == "clear") {
        Schedule::clearAutoOn();
        return okJson("autoon_clear");
    }
    uint8_t threshold = static_cast<uint8_t>(rest.toInt());
    if (threshold == 0 || !Schedule::setAutoOn(threshold)) {
        return errJson("invalid temperature, use autoon/28 (10-45)");
    }
    return okJson("autoon_set");
}

} // namespace

String execute(const String& cmd) {
    if (cmd == "power/on") {
        LgAc::powerOn();
        return okJson("power_on");
    }
    if (cmd == "power/off") {
        LgAc::powerOff();
        return okJson("power_off");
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
    if (cmd.startsWith("autoon/")) {
        return executeAutoOn(cmd.substring(7));
    }
    if (cmd == "status") {
        return statusJson();
    }
    return errJson("unknown command");
}

} // namespace Commands
