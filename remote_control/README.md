# LG AC Remote - ESP32 Prototype

## 폴더 구조

```
remote_control/
├── platformio.ini         # PlatformIO 프로젝트 설정
├── web/
│   └── remote.html        # 유일한 웹 UI (MQTT 기반, 집 안/밖 공용, ESP32에는 안 올라감)
└── src/
    ├── secrets.h          # WiFi SSID/PW, MQTT 자격증명 (Git 미추적)
    ├── Config.h           # GPIO/상수
    ├── LgAc.h/.cpp        # LG AC IR 제어
    ├── Commands.h/.cpp    # HTTP/MQTT 공용 명령 처리
    ├── Mqtt.h/.cpp        # 클라우드 MQTT 브로커 연결
    └── main.cpp           # WiFi + 로컬 HTTP API 서버
```

웹 UI는 `web/remote.html` 하나뿐이다. ESP32는 이 파일을 서빙하지 않는다 — 로컬 파일로
열거나 개인 정적 호스팅에 올려서 쓰고, 항상 MQTT로 ESP32와 통신한다(집 안/밖 구분 없음).
로컬 HTTP API(`/power/on` 등)는 브로커 없이 curl 등으로 직접 테스트하거나 디버깅할 때
쓰라고 남겨뒀다.

## 준비

1. `src/secrets.h`에 실제 WiFi/MQTT 정보 입력 (secrets.example.h 참고)
2. VS Code + PlatformIO 플러그인에서 프로젝트 열기
3. Build & Upload
4. `web/remote.html`을 로컬에서 열어서 사용 (브로커 접속 정보가 파일에 그대로 들어있으니
   공개 웹에 올리지 말 것)

## 엔드포인트

| Method | Path | 설명 |
|--------|------|------|
| GET | `/power/on` | 전원 켜기 |
| GET | `/power/off` | 전원 끄기 |
| GET | `/mode/cool` | 냉방 |
| GET | `/mode/dry` | 제습 |
| GET | `/mode/fan` | 송풍 |
| GET | `/mode/auto` | 자동 |
| GET | `/fan/{low\|mid\|high\|auto}` | 바람 세기 |
| GET | `/temp/{value}` | 온도 설정 (예: `/temp/24`) |
| GET | `/swing/v/toggle` | 상하바람 토글 |
| GET | `/swing/h/toggle` | 좌우바람 토글 |
| GET | `/sched/{on\|off}/{HH:MM\|clear}` | 매일 반복 스케줄 |
| GET | `/timer/{on\|off}/{minutes}`, `/timer/cancel` | 지속시간 타이머 |
| GET | `/autoon/{tempC\|clear}` | 실내온도가 tempC 이상이면 냉방으로 자동 전원 ON |
| GET | `/status` | 마지막 상태 JSON |

같은 명령 문자열(`power/on`, `swing/v/toggle` 등)을 MQTT 명령 토픽으로 발행해도 동일하게
동작한다 (`Commands::execute()` 공용 처리).

## 개발 팁

- IR 수신 테스트 시 `LgAc::enableReceiver(true)` 호출 후 리모컨 버튼 눌러 캡처
- ESP32 IP가 변하지 않도록 공유기에서 고정 IP 또는 mDNS `esp32-ac.local` 사용
