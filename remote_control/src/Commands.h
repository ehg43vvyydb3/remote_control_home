#pragma once

#include <Arduino.h>

// ============================================================
// Commands.h - HTTP API와 MQTT가 공유하는 명령 처리
// cmd 형식은 HTTP 경로에서 맨 앞 '/'만 뺀 것과 동일: "power/on",
// "mode/cool", "temp/24", "status" 등. 반환값은 항상 JSON 문자열.
// ============================================================

namespace Commands {

String execute(const String& cmd);
String statusJson();

} // namespace Commands
