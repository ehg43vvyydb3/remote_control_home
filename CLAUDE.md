# CLAUDE.md

LG 휘센 에어컨(천장형, 디스플레이 없음)을 ESP32로 IR 제어하는 프로젝트.
설계 결정과 이력은 [plan.md](plan.md)가 원본이다 — 여기는 작업할 때 바로 필요한
사실과, 다시 밟기 쉬운 시행착오만 요약한다.

## 구조

- `remote_control/` — PlatformIO 프로젝트 (펌웨어 본체). 환경 2개:
  - `esp32-s3-devkitc-1` — 거실 (IR 수신 모듈 있음, 캡처/루프백 디버깅용)
  - `esp32-s3-bedroom` — 안방 (`-DDEVICE_BEDROOM`, 수신 모듈 없음)
  - 기기별 분기(핀/토픽/호스트네임)는 전부 `src/Config.h`의 `#if defined(DEVICE_BEDROOM)`
- `remote_control/web/remote.html` — 유일한 웹 UI (MQTT, 거실/안방 드롭다운).
  **gitignore됨** — HiveMQ 자격증명이 하드코딩돼 있어서. `src/secrets.h`도 동일.
- `bedroom_ide/` — 안방 펌웨어의 Arduino IDE용 사본 (gitignore됨). PlatformIO 원본을
  고치면 자동으로 안 따라가니 필요 시 수동 복사.

## 하드웨어 (두 기기 공통 핀)

| 기능 | GPIO |
|---|---|
| IR 송신 | 4 |
| IR 수신 (거실만 배선) | 5 |
| DHT11 | 6 |

- 거실: ESP32-S3 DevKitC-1 (8MB flash), USB-시리얼 칩 CH343 → 보통 COM5
- 안방: "C3 SuperMini"로 팔린 보드지만 **실리콘은 S3** (esptool 칩 감지로 확인,
  라벨 오표기 클론). 4MB flash. 네이티브 USB(VID 303A) → COM6/COM7로 잡힘
- IR 송신 모듈은 5V 전원 권장 (3.3V는 사거리 짧아짐). DevKitC-1의 "5Vin" 핀은
  입력 전용이라 전원 출력 안 됨

## 안방 SuperMini 보드 다룰 때 (시행착오 요약)

1. **자동 리셋 회로가 없다.** 업로드 전 BOOT 누른 채 RESET(다운로드 모드 진입),
   업로드 후 RESET 한 번 더(앱 부팅). esptool의 "Hard resetting" 메시지는 실제로
   안 먹힌다.
2. **flash_size를 4MB로 명시해야 한다** (`board_upload.flash_size = 4MB`).
   DevKitC-1 보드 정의(8MB)를 그대로 쓰면 이미지 헤더 불일치로 부팅 직후
   `spi_flash: Detected size(4096k) smaller...` 크래시-재부팅 무한 루프. 이 증상은
   "부트로더에 갇힘"처럼 보이므로 헷갈리지 말 것.
3. **`-DARDUINO_USB_CDC_ON_BOOT=1` 필수.** USB-시리얼 칩이 없어서 이 플래그가
   없으면 Serial이 UART0 핀으로 나가고 USB 시리얼 모니터에 아무것도 안 보인다.
   (시스템 레벨 로그만 USB로 미러링되어 보여서 더 헷갈림)
4. **WiFi는 안테나 간섭에 민감.** 브레드보드 한가운데 꽂으면 status=6으로 연결
   실패를 반복한다. 보드를 브레드보드 밖에 두고 점퍼로만 연결할 것.
5. **BSSID 강제 지정 연결은 하지 말 것.** 신호 강한 AP를 골라 `WiFi.begin(ssid,
   pass, 0, bssid)`로 고정 접속하는 로직을 시도했다가 이 공유기(U+ 계열)에서
   AUTH_FAIL(202)만 반복됐다. 평범한 `WiFi.begin(ssid, pass)`가 정답 (2026-07-22).

## IR 프로토콜 (LG, 6711A20070P 리모컨 실측)

- 라이브러리는 IRremoteESP8266의 `IRLgAc`. 대부분 기본 매핑과 일치하지만:
  - 바람세기 "약" = `kLgAcFanLowest`(0), `kLgAcFanLow`(1) 아님
  - 상하바람 = 토글형, `kLgAcSwingVToggle`(0x8810001)
  - 좌우바람 = 토글형, 라이브러리에 없는 이 리모컨 고유 raw `0x8813004`
- **스윙 raw 전송은 반드시 별도 `IRLgAc` 객체로** (`lgAcSwing`). 상태 전송용 객체에
  `setRaw()`하면 power/mode/temp/fan 비트가 오염되어 다음 명령이 깨진다 (실측 버그).
- `setTemp()`는 모드를 냉방으로 강제한다 — 자동 모드에서 "온도 낮췄는데 안 시원함"
  재발 방지 (의도된 동작이니 제거하지 말 것).
- 검증 방법: 거실 보드의 IR 수신 모듈이 자기 송신을 루프백으로 잡아서 디코딩해준다.
  시리얼 로그로 보낸 코드가 의도대로인지 즉시 확인 가능.

## 검증/디버깅 팁

- 이 환경(Claude Code 셸)에서 `pio device monitor`가 출력을 못 잡는 경우가 잦다.
  안 잡히면 사용자에게 Arduino IDE 시리얼 모니터로 확인 요청이 빠르다.
- 업로드 전 COM 포트를 물고 있는 잔여 `pio`/`python` 프로세스 확인 후 kill.
- 시리얼 없이도 끝단 검증 가능: MQTT 브로커에 `ac/lgac1/cmd`(거실) 또는
  `ac/lgac2/cmd`(안방)로 `status`를 발행하고 같은 이름의 `.../status` 토픽 구독.
  paho-mqtt 스크립트 예시가 대화 이력에 있음 (자격증명은 `secrets.h` 참고).
- 로컬 HTTP API(`http://esp32-ac.local/...`)는 curl 디버깅용으로 유지 중.
  명령 문자열은 HTTP 경로에서 앞 `/`만 뗀 것과 동일 (`Commands::execute()` 공용).
- **PubSubClient 기본 패킷 버퍼는 256B.** status JSON에 규칙(`rules[]`) 등을 추가해
  이 크기를 넘으면 `client.publish()`가 조용히 실패한다 (에러 없이 그냥 안 보냄, HTTP는
  이 제한 없어서 영향 없음). `Mqtt::begin()`에서 `setBufferSize(1024)`로 여유있게
  잡아둠 — status에 필드를 더 추가할 땐 이 한도도 같이 고려할 것 (2026-07-23 실측).

## 빌드/업로드

```sh
cd remote_control
pio run                                   # 두 환경 모두
pio run -e esp32-s3-bedroom -t upload --upload-port COM7   # 안방 (수동 리셋 필요)
pio run -e esp32-s3-devkitc-1 -t upload --upload-port COM5 # 거실
```

Arduino IDE로 안방 빌드 시: Board=ESP32S3 Dev Module, USB CDC On Boot=Enabled,
Flash Size=4MB, Partition Scheme=Huge APP.

## 향후 계획 (plan.md 11장)

- 두 기기 모두 정품 ESP32-C3로 통일 예정 (현 SuperMini는 리셋이 번거로움).
  코드는 env 추가만으로 준비돼 있고, C3 빌드가 플래시 40%/RAM 12%로 여유 확인됨.
- OTA/Home Assistant/IR 학습은 의도적으로 보류 중 — 멋대로 추가하지 말 것.
