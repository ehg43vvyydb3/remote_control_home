#include "RoomSensor.h"
#include "Config.h"

#include <DHTesp.h>

namespace RoomSensor {

namespace {

DHTesp dht;
Reading reading{false, 0.0f, 0.0f, 0};
unsigned long lastReadMillis = 0;

} // namespace

void begin() {
    dht.setup(PIN_DHT, DHTesp::DHT11);
    Serial.println("[RoomSensor] DHT11 initialized");
}

void loop() {
    unsigned long now = millis();
    if (now - lastReadMillis < DHT_READ_INTERVAL_MS) {
        return;
    }
    lastReadMillis = now;

    TempAndHumidity th = dht.getTempAndHumidity();
    if (dht.getStatus() == DHTesp::ERROR_NONE) {
        reading.valid = true;
        reading.tempC = th.temperature;
        reading.humidity = th.humidity;
        reading.measuredAt = now;
    } else {
        // 실패 시 이전 값 유지, 로그만 남김 (DHT11은 간헐적 실패가 흔함).
        // 단, 이 상태가 오래 지속되면(배선 불량 등) 낡은 값을 계속 유효한 것처럼
        // Rule 판단에 쓰게 되므로 일정 시간 이상 실패하면 무효 처리한다.
        Serial.printf("[RoomSensor] read failed: %s\n", dht.getStatusString());
        if (reading.valid && now - reading.measuredAt > DHT_STALE_TIMEOUT_MS) {
            Serial.println("[RoomSensor] no valid reading in a while, marking stale");
            reading.valid = false;
        }
    }
}

const Reading& get() {
    return reading;
}

} // namespace RoomSensor
