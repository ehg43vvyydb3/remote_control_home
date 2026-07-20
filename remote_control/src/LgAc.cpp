#include "LgAc.h"
#include "Config.h"

#include <IRrecv.h>
#include <IRremoteESP8266.h>
#include <IRutils.h>
#include <ir_LG.h>

// ============================================================
// LgAc.cpp - LG 휘센 에어컨 IR 제어
// ============================================================

namespace LgAc {

namespace {

IRrecv  irrecv(PIN_IR_RX, 1024, 50, true);  // 50us timeout (LG 프로토콜용)
IRLgAc  lgAc(PIN_IR_TX);

State   currentState{
    .power        = false,
    .mode         = Mode::COOL,
    .fan          = Fan::AUTO,
    .temp         = LG_AC_TEMP_DEFAULT,
    .lastUpdatedAt = 0
};

bool    receiverEnabled = false;

void refreshStateTimestamp() {
    currentState.lastUpdatedAt = millis();
}

void sendCurrentState() {
    lgAc.setPower(currentState.power);
    lgAc.setTemp(currentState.temp);

    switch (currentState.mode) {
        case Mode::COOL: lgAc.setMode(kLgAcCool); break;
        case Mode::DRY:  lgAc.setMode(kLgAcDry);  break;
        case Mode::FAN:  lgAc.setMode(kLgAcFan);  break;
        case Mode::AUTO: lgAc.setMode(kLgAcAuto); break;
    }

    switch (currentState.fan) {
        case Fan::WEAK:   lgAc.setFan(kLgAcFanLow);    break;
        case Fan::MEDIUM: lgAc.setFan(kLgAcFanMedium); break;
        case Fan::STRONG: lgAc.setFan(kLgAcFanMax);    break;
        case Fan::AUTO:   lgAc.setFan(kLgAcFanAuto);   break;
    }

    // IRLgAc::send()'s repeat param is *additional* repeats after the first send.
    lgAc.send(IR_REPEAT - 1);

    refreshStateTimestamp();

    Serial.printf("[LgAc] Sent power=%s mode=%d temp=%d code=0x%08X\n",
                  currentState.power ? "on" : "off",
                  static_cast<int>(currentState.mode),
                  currentState.temp,
                  lgAc.getRaw());
}

} // namespace

void begin() {
    lgAc.begin();
    lgAc.calibrate();

    if (receiverEnabled) {
        irrecv.setUnknownThreshold(12);
        irrecv.enableIRIn();
    }

    lgAc.setTemp(LG_AC_TEMP_DEFAULT);
    lgAc.setMode(kLgAcCool);

    Serial.println("[LgAc] Initialized");
}

void powerOn() {
    currentState.power = true;
    sendCurrentState();
}

void powerOff() {
    currentState.power = false;
    sendCurrentState();
}

void setMode(Mode mode) {
    currentState.mode = mode;
    sendCurrentState();
}

void setTemp(uint8_t celsius) {
    if (celsius < LG_AC_TEMP_MIN) {
        celsius = LG_AC_TEMP_MIN;
    } else if (celsius > LG_AC_TEMP_MAX) {
        celsius = LG_AC_TEMP_MAX;
    }
    currentState.temp = celsius;
    sendCurrentState();
}

void setFan(Fan fan) {
    currentState.fan = fan;
    sendCurrentState();
}

const State& getState() {
    return currentState;
}

void enableReceiver(bool enable) {
    receiverEnabled = enable;
}

void handleReceiver() {
    if (!receiverEnabled) {
        return;
    }

    decode_results results;
    if (irrecv.decode(&results)) {
        Serial.printf("[LgAc::RX] decode_type=%d bits=%d ",
                      results.decode_type, results.bits);
        Serial.print("value=");
        Serial.println(results.value, HEX);

        if (results.decode_type == decode_type_t::LG ||
            results.decode_type == decode_type_t::LG2) {
            Serial.println("[LgAc::RX] LG/LG2 프로토콜로 디코딩됨");
        } else {
            Serial.println("[LgAc::RX] UNKNOWN");
            Serial.print("rawData: ");
            for (uint16_t i = 1; i < results.rawlen; ++i) {
                Serial.print(results.rawbuf[i] * RAWTICK);
                if (i + 1 < results.rawlen) {
                    Serial.print(",");
                }
            }
            Serial.println();
        }

        irrecv.resume();
    }
}

} // namespace LgAc
