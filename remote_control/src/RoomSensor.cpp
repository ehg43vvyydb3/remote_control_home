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
        // 실패 시 이전 값 유지, 로그만 남김 (DHT11은 간헐적 실패가 흔함)
        Serial.printf("[RoomSensor] read failed: %s\n", dht.getStatusString());
    }
}

const Reading& get() {
    return reading;
}

} // namespace RoomSensor
