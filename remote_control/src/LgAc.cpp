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

// 6711A20070P 리모컨의 좌우바람 버튼 실측 raw 코드 (2026-07-20 캡처).
// 0x8813 상위 시그니처는 라이브러리의 SwingV 계열과 같지만, position 필드가
// 라이브러리가 아는 kLgAcSwingH*/kLgAcSwingV* 어떤 상수와도 안 맞는 이 리모컨
// 고유 값이라 상수 대신 실측값을 그대로 재전송한다. (사용자 확인: "좌우 스윙일거야")
constexpr uint32_t kLgAcSwingHToggleRaw = 0x8813004;

// 파워냉방(제트쿨) 버튼 실측 raw 코드 (2026-08-03 캡처, 6711A20070P 리모컨, 거실
// 보드 IR 수신 모듈로 루프백 확인). 단일 프레임으로 전원ON+냉방+15도+전용 팬단계를
// 한 번에 지정한다. IRLgAc 라이브러리는 이 팬 값을 모른다("UNKNOWN"으로 디코딩) -
// 상태 필드 조합이 아니라 리모컨이 실제로 보내는 그대로를 재전송해야 하는 이유.
constexpr uint32_t kLgAcPowerCoolRaw = 0x8810089;

IRrecv  irrecv(PIN_IR_RX, 1024, 50, true);  // 50us timeout (LG 프로토콜용)
IRLgAc  lgAc(PIN_IR_TX);
IRLgAc  lgAcDecoder(PIN_IR_TX);  // RX로 캡처한 신호 해석 전용 (송신 안 함)
// 스윙 토글 raw 코드 전송 전용. lgAc와 분리해두지 않으면 setRaw()가 lgAc의
// power/mode/temp/fan 상태 비트를 통째로 덮어써서, 다음 전원/모드 명령이 깨진
// 잔여 비트와 섞여 나간다 (2026-07-20 실측: 스윙 토글 이후 전원 ON이 안 먹던 원인).
IRLgAc  lgAcSwing(PIN_IR_TX);
// 파워냉방 raw 전송 전용 - lgAc에 setRaw()하면 스윙과 같은 이유로 power/mode/temp/fan
// 상태 비트가 오염된다.
IRLgAc  lgAcPowerCool(PIN_IR_TX);

State   currentState{
    .power        = false,
    .mode         = Mode::COOL,
    .fan          = Fan::AUTO,
    .temp         = LG_AC_TEMP_DEFAULT,
    .swingV       = false,
    .swingH       = false,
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
        // 실제 리모컨 캡처 결과 "약"의 raw 값은 kLgAcFanLow(1)가 아니라
        // kLgAcFanLowest(0)였다 (2026-07-20 실측, 6711A20070P 리모컨).
        case Fan::WEAK:   lgAc.setFan(kLgAcFanLowest); break;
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
    lgAcSwing.begin();
    lgAcSwing.calibrate();
    lgAcPowerCool.begin();
    lgAcPowerCool.calibrate();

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
    // 모드가 자동/제습/송풍으로 남아있으면 온도를 세게 잡아도 실제로 안 시원해질
    // 수 있어서(2026-07-22 실측: 자동 모드에서 압축기 소극 가동), 온도를 직접
    // 설정하면 항상 냉방으로 강제한다.
    currentState.mode = Mode::COOL;
    sendCurrentState();
}

void setFan(Fan fan) {
    currentState.fan = fan;
    sendCurrentState();
}

void toggleSwingV() {
    // 6711A20070P 리모컨의 상하바람 버튼은 상태 지정형이 아니라 토글형이다
    // (2026-07-20 실측: kLgAcSwingVToggle과 정확히 일치하는 raw 코드 확인).
    // 그래서 목표 각도를 직접 보낼 수 없고, 매번 토글 신호만 반복 전송한다.
    lgAcSwing.setRaw(kLgAcSwingVToggle, decode_type_t::LG);
    lgAcSwing.send(IR_REPEAT - 1);

    currentState.swingV = !currentState.swingV;
    refreshStateTimestamp();

    Serial.printf("[LgAc] Sent SwingV toggle (estimated swingV=%s)\n",
                  currentState.swingV ? "on" : "off");
}

void toggleSwingH() {
    // SwingV와 마찬가지로 토글형 버튼 (kLgAcSwingHToggleRaw 정의부 설명 참고).
    lgAcSwing.setRaw(kLgAcSwingHToggleRaw, decode_type_t::LG);
    lgAcSwing.send(IR_REPEAT - 1);

    currentState.swingH = !currentState.swingH;
    refreshStateTimestamp();

    Serial.printf("[LgAc] Sent SwingH toggle (estimated swingH=%s)\n",
                  currentState.swingH ? "on" : "off");
}

void powerCool() {
    // 리모컨이 실제로 보내는 단일 프레임을 그대로 재전송 - 전원ON+냉방+15도+전용
    // 팬단계가 한 번에 지정된다(개별 조정 불가). currentState는 캡처된 프레임의
    // 디코딩 결과(power=on, mode=cool, temp=15)에 맞춰 갱신해 status가 실제와
    // 어긋나지 않게 한다.
    lgAcPowerCool.setRaw(kLgAcPowerCoolRaw, decode_type_t::LG);
    lgAcPowerCool.send(IR_REPEAT - 1);

    currentState.power = true;
    currentState.mode = Mode::COOL;
    currentState.temp = 15;
    currentState.fan = Fan::JET;
    refreshStateTimestamp();

    Serial.println("[LgAc] Sent PowerCool (power=on mode=cool temp=15 fan=jet)");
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
        Serial.println("---- [LgAc::RX] ----");
        Serial.printf("protocol=%s bits=%d value=0x%llX\n",
                      typeToString(results.decode_type).c_str(),
                      results.bits, results.value);

        if (results.decode_type == decode_type_t::LG ||
            results.decode_type == decode_type_t::LG2) {
            const uint32_t code = static_cast<uint32_t>(results.value);
            lgAcDecoder.setRaw(code, results.decode_type);

            Serial.printf("checksum_valid=%s\n",
                          IRLgAc::validChecksum(code) ? "yes" : "no");
            Serial.println(lgAcDecoder.toString());

            if (lgAcDecoder.isOffCommand()) {
                Serial.println("=> OFF 커맨드");
            } else if (lgAcDecoder.isLightToggle()) {
                Serial.println("=> LIGHT 토글");
            } else if (lgAcDecoder.isSwing()) {
                Serial.printf(
                    "=> SWING 신호: isSwingV=%d isSwingH=%d isVaneSwingV=%d isSwingVToggle=%d\n",
                    lgAcDecoder.isSwingV(), lgAcDecoder.isSwingH(),
                    lgAcDecoder.isVaneSwingV(), lgAcDecoder.isSwingVToggle());
            } else {
                Serial.printf(
                    "=> 일반 상태: power=%d mode=%d temp=%d fan=%d\n",
                    lgAcDecoder.getPower(), lgAcDecoder.getMode(),
                    lgAcDecoder.getTemp(), lgAcDecoder.getFan());
            }
        } else {
            // 거실은 수신 모듈이 상시 켜져 있어(HAS_IR_RX) 주변 잡음/타 리모컨 신호도
            // 여기로 잡힌다. 버퍼(최대 1024엔트리)를 통째로 찍으면 Serial.print가
            // 수백ms씩 loop()를 막아 그 사이 들어온 MQTT 명령이 지연/유실된다 - 거실
            // 보드만 "가끔 반응 없음" 증상을 보인 원인으로 추정(2026-08-03). 실제
            // 리모컨 캡처는 대부분 200엔트리 이내라 디버깅 용도로는 이걸로 충분하다.
            constexpr uint16_t kMaxDumpEntries = 200;
            uint16_t totalEntries = results.rawlen - 1;
            uint16_t dumpEntries = totalEntries < kMaxDumpEntries ? totalEntries : kMaxDumpEntries;

            Serial.println("UNKNOWN 프로토콜, raw timing 기록:");
            Serial.print("rawData (");
            Serial.print(totalEntries);
            Serial.print("): ");
            for (uint16_t i = 1; i <= dumpEntries; ++i) {
                Serial.print(results.rawbuf[i] * RAWTICK);
                if (i < dumpEntries) {
                    Serial.print(",");
                }
            }
            if (totalEntries > kMaxDumpEntries) {
                Serial.printf(" ...(%u개 생략)", totalEntries - kMaxDumpEntries);
            }
            Serial.println();
        }

        irrecv.resume();
    }
}

} // namespace LgAc
