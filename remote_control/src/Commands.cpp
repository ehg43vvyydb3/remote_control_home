#include "Commands.h"
#include "LgAc.h"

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
    doc["temp"]  = st.temp;
    doc["lastUpdatedAt"] = st.lastUpdatedAt;

    String body;
    serializeJson(doc, body);
    return body;
}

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
    if (cmd == "status") {
        return statusJson();
    }
    return errJson("unknown command");
}

} // namespace Commands
