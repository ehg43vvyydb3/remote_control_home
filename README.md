# LG 휘센 에어컨 IR 리모컨 (ESP32-S3)

LG 휘센 천장형 에어컨(디스플레이 없음)을 ESP32-S3로 IR 제어하는 프로젝트. 거실/안방
두 대를 각각 별도 ESP32-S3 보드로 제어하며, 클라우드 MQTT 브로커를 통해 집 안/밖
구분 없이 원격 제어한다.

## 하드웨어

두 기기 공통 GPIO:

| 기능 | GPIO |
|---|---|
| IR 송신 | 4 |
| IR 수신 (거실만 배선) | 5 |
| DHT11 온습도 | 6 |

- IR 송신 모듈은 5V 전원 권장 (3.3V는 사거리가 짧아짐)
- 거실: ESP32-S3 DevKitC-1, IR 수신 모듈 있음 (자기 송신을 루프백으로 캡처해 디버깅용)
- 안방: "C3 SuperMini"로 팔리지만 실리콘은 S3인 보드, IR 수신 모듈 없음

## 프로젝트 구조

```
.
├── .gitignore
├── CLAUDE.md                     # 하드웨어/펌웨어 시행착오 요약
├── README.md                     # 이 파일
│
├── web/                            # 웹 UI (거실/안방 공통, PlatformIO 프로젝트와 독립)
│   ├── remote.html                 # MQTT 기반 리모컨 (gitignore됨 - 브로커 자격증명 포함)
│   └── remote.html.example         # remote.html 템플릿
│
└── remote_control/                # PlatformIO 프로젝트
    ├── platformio.ini             # 환경: esp32-s3-devkitc-1(거실) / esp32-s3-bedroom(안방)
    └── src/
        ├── secrets.h              # WiFi/MQTT 자격증명 (gitignore됨)
        ├── secrets.example.h      # secrets.h 템플릿
        ├── Config.h               # GPIO/상수, 기기별(#if DEVICE_BEDROOM) 분기
        ├── LgAc.h/.cpp            # LG AC IR 송수신 래퍼 (IRremoteESP8266 IRLgAc)
        ├── Commands.h/.cpp        # HTTP/MQTT 공용 명령 처리
        ├── Schedule.h/.cpp        # 매일 스케줄 + 타이머 + 조건부 자동 규칙
        ├── RoomSensor.h/.cpp      # DHT11 온습도 읽기
        ├── Mqtt.h/.cpp            # 클라우드 MQTT 브로커 연결
        └── main.cpp               # WiFi + 로컬 HTTP API 서버
```

웹 UI는 `web/remote.html` 하나뿐이다. ESP32는 이 파일을 서빙하지 않는다 — 로컬에서
열거나 개인 정적 호스팅에 올려서 쓰고, 항상 MQTT로 ESP32와 통신한다(집 안/밖 구분 없음).
로컬 HTTP API(`/power/on` 등, `http://esp32-ac.local/...`)는 브로커 없이 curl 등으로
직접 테스트하거나 디버깅할 때 쓰라고 남겨뒀다.

## 준비

1. `remote_control/src/secrets.example.h`를 `secrets.h`로 복사 후 실제 WiFi/MQTT 정보 입력
2. `web/remote.html.example`을 `remote.html`로 복사 후 브로커 접속 정보 입력
3. VS Code + PlatformIO 플러그인에서 `remote_control` 폴더 열기

## 빌드 & 업로드

```sh
cd remote_control
pio run                                                     # 두 환경 모두 빌드
pio run -e esp32-s3-devkitc-1 -t upload --upload-port COM5  # 거실
pio run -e esp32-s3-bedroom -t upload --upload-port COM7    # 안방 (수동 리셋 필요, CLAUDE.md 참고)
```

안방 보드는 자동 리셋 회로가 없어서, 업로드 전 BOOT 누른 채 RESET(다운로드 모드),
업로드 후 RESET 한 번 더(앱 부팅)가 필요하다. 자세한 시행착오는 `CLAUDE.md` 참고.

## 명령어

HTTP GET 경로(`/`를 뗀 문자열)와 MQTT 커맨드 토픽 페이로드가 동일한 문자열을 공유한다
(`Commands::execute()` 공용 처리). MQTT 토픽은 `ac/lgac1/cmd`(거실) / `ac/lgac2/cmd`(안방)에
발행, 응답은 같은 이름의 `.../status`에서 구독.

| 명령 | 설명 |
|---|---|
| `power/on`, `power/off` | 전원 |
| `mode/{cool\|dry\|fan\|auto}` | 운전 모드 |
| `temp/{value}` | 온도 설정 (18~30, 예: `temp/24`). 모드를 냉방으로 강제 |
| `fan/{low\|mid\|high\|auto}` | 바람 세기 |
| `swing/v/toggle`, `swing/h/toggle` | 상하/좌우 바람(토글 방식) |
| `sched/on/{HH:MM}[/{temp}]` | 매일 반복 켜기 (온도는 선택, 생략 시 온도 변경 안 함) |
| `sched/off/{HH:MM}` | 매일 반복 끄기 |
| `sched/{on\|off}/clear` | 매일 스케줄 해제 |
| `timer/{on\|off}/{minutes}`, `timer/cancel` | 지속시간 타이머 |
| `rule/add/{on\|on:temp\|off}/{tempCond}/{timeCond}/{and\|or}` | 조건부 자동 규칙 추가 (최대 8개) |
| `rule/edit/{id}/...` | 규칙 수정 (형식은 add와 동일) |
| `rule/remove/{id}` | 규칙 삭제 |
| `status` | 마지막 상태 JSON (전원/모드/온도/실내온습도/스케줄/규칙 포함) |

- `tempCond`: `off` \| `ge:28` \| `le:22` (실내온도 조건)
- `timeCond`: `off` \| `22:00-06:00` (시간대 조건, 자정 넘김 지원)
- `on:24`처럼 액션에 콜론+온도를 붙이면 규칙 발동 시 전원 ON과 함께 그 온도로 `setTemp`도
  호출한다. 온도 목표를 맞추려고 전원을 껐다 켰다 반복하면 인버터 압축기 재시동 손실이
  생겨 비효율적이라, 스케줄/규칙은 켜둔 채 온도만 조정하는 쪽을 권장.

## 참고

설계 결정 이력과 하드웨어 시행착오는 `CLAUDE.md`에 정리되어 있다.
