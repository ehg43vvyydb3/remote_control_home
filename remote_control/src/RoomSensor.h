#pragma once

#include <Arduino.h>

// ============================================================
// RoomSensor.h - DHT11 온습도 센서
// 주기적으로 읽어 마지막 정상값을 캐시. 읽기 실패해도 이전 값 유지.
// ============================================================

namespace RoomSensor {

struct Reading {
    bool  valid;      // 한 번이라도 정상 측정된 적 있는지
    float tempC;
    float humidity;
    unsigned long measuredAt;  // millis
};

void begin();
void loop();  // loop()에서 호출 (내부에서 주기 조절)

const Reading& get();

} // namespace RoomSensor
