# CLAUDE.md

LG 휘센 에어컨(천장형, 디스플레이 없음)을 ESP32로 IR 제어하는 프로젝트.
설계 결정과 이력은 git 커밋 로그와 `README.md`를 원본으로 삼는다 — 여기는 작업할 때
바로 필요한 사실과, 다시 밟기 쉬운 시행착오만 요약한다.

GitHub: https://github.com/ehg43vvyydb3/remote_control_home (public). 초기 설계 노트
(`plan.md`)는 개인 작업용이라 의도적으로 git에서 제외했다(.gitignore) — 지금은 로컬
파일 자체도 사고로 유실된 상태라 참고할 수 없다 (아래 "Git/저장소 관리" 참고).

## 구조

- `remote_control/` — PlatformIO 프로젝트 (펌웨어 본체). 환경 3개:
  - `esp32-c3-livingroom` — 거실, **현재 실사용 중** (2026-08-03 정품 C3 SuperMini로 교체
    완료). IR 수신 모듈 배선되어 있으나 평소엔 비활성 (아래 "IR 수신" 항목 참고)
  - `esp32-s3-devkitc-1` — 거실 구(舊) 환경, DevKitC-1 보드용. 실물은 이미 C3로
    교체되어 더 안 씀 - 당장 지우진 않았지만 업로드 대상 아님
  - `esp32-s3-bedroom` — 안방 (`-DDEVICE_BEDROOM`, IR 수신 모듈 없음). 아직 라벨
    오표기 S3 SuperMini 클론 그대로 - C3 교체 안 됨
  - 기기별 분기(핀/토픽/호스트네임)는 전부 `src/Config.h`의 `#if defined(DEVICE_BEDROOM)`
- `web/remote.html` — 유일한 웹 UI (MQTT, 거실/안방 드롭다운). `remote_control/` 밖의
  최상위 폴더 — 두 보드가 공유하는 자원이라 특정 PlatformIO 프로젝트에 안 묶여 있음.
  **gitignore됨** — HiveMQ 자격증명이 하드코딩돼 있어서. `remote_control/src/secrets.h`도
  동일. 둘 다 `*.example` 템플릿(플레이스홀더 자격증명)이 커밋되어 있으니, 새로 세팅할
  땐 그걸 복사해서 실제 값 채우면 됨.
- `bedroom_ide/` — 안방 펌웨어의 Arduino IDE용 사본 (gitignore됨). PlatformIO 원본을
  고치면 자동으로 안 따라가니 필요 시 수동 복사.

## 하드웨어 (두 기기 공통 핀)

| 기능 | GPIO |
|---|---|
| IR 송신 | 4 |
| IR 수신 (거실만 배선) | 5 |
| DHT11 | 6 |

- 거실: 정품 ESP32-C3 SuperMini (2026-08-03 교체, `esp32-c3-livingroom` 환경).
  4MB flash. 네이티브 USB(VID 303A) → 포트 번호는 뽑을 때마다 바뀔 수 있음
  (`pio device list`로 확인, 최근엔 COM8)
- 안방: "C3 SuperMini"로 팔린 보드지만 **실리콘은 S3** (esptool 칩 감지로 확인,
  라벨 오표기 클론). 4MB flash. 네이티브 USB(VID 303A) → COM6/COM7로 잡힘
- IR 송신 모듈은 5V 전원 권장 (3.3V는 사거리 짧아짐). (구)거실 DevKitC-1의 "5Vin"
  핀은 입력 전용이라 전원 출력 안 됐음 - C3 SuperMini는 해당 사항 없음

## SuperMini 계열 보드 다룰 때 (시행착오 요약, 원래 안방 기준 - 거실도 SuperMini라 아마 해당)

1. **자동 리셋 회로가 없다.** 업로드 전 BOOT 누른 채 RESET(다운로드 모드 진입),
   업로드 후 RESET 한 번 더(앱 부팅). esptool의 "Hard resetting" 메시지는 실제로
   안 먹힌다. (거실 C3 SuperMini는 2026-08-03 최초 업로드 때 이 과정 없이도
   `pio run -t upload`가 성공은 했음 - 그런데 앱이 실제로 떴는지는 시리얼로 확인
   못 함, CLAUDE.md "검증/디버깅 팁" 참고. 반응 없으면 수동 RESET부터 시도할 것)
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
  - 파워냉방(제트쿨) = 상태 지정형이 아니라 단일 raw 프레임 `0x8810089`
    (전원ON+냉방+15도+라이브러리가 모르는 전용 팬단계가 한 번에 인코딩됨,
    2026-08-03 캡처). 온도/팬 개별 조정 불가 - `LgAc::powerCool()`이 그대로 재전송.
- **스윙/파워냉방 raw 전송은 반드시 별도 `IRLgAc` 객체로** (`lgAcSwing`,
  `lgAcPowerCool`). 상태 전송용 객체에 `setRaw()`하면 power/mode/temp/fan 비트가
  오염되어 다음 명령이 깨진다 (실측 버그).
- `setTemp()`는 모드를 냉방으로 강제한다 — 자동 모드에서 "온도 낮췄는데 안 시원함"
  재발 방지 (의도된 동작이니 제거하지 말 것).
- 검증 방법: 거실 보드의 IR 수신 모듈이 자기 송신을 루프백으로 잡아서 디코딩해준다.
  시리얼 로그로 보낸 코드가 의도대로인지 즉시 확인 가능. 단, **IR 수신은 평소 꺼둠**
  (아래 항목) - 캡처/검증할 땐 `main.cpp`의 `LgAc::enableReceiver(false)`를 잠깐
  `true`(또는 `HAS_IR_RX`)로 바꿔 재빌드/업로드해야 함.
- **IR 수신은 평소 비활성 상태로 둔다 (2026-08-03 실측 버그 수정).** 거실 보드가
  HAS_IR_RX=true라고 상시 켜뒀더니, 주변 잡음/타 리모컨 신호를 잡을 때마다
  `LgAc::handleReceiver()`가 raw 버퍼(최대 1024엔트리)를 통째로 `Serial.print`해서
  최악의 경우 수백ms씩 `loop()`를 블로킹했다. 그 사이 `Mqtt::loop()`가 안 돌아서
  웹 UI(MQTT 경로) 명령이 지연되거나, 블로킹이 길면 PubSubClient 15초 keepalive를
  넘겨 명령이 아예 유실됐다 - "거실 보드만 가끔 반응 없음" 증상의 원인이었음.
  수정: raw 덤프를 200엔트리로 캡핑(`LgAc.cpp`) + `main.cpp`에서 부팅 시
  `LgAc::enableReceiver(false)`로 고정(더 이상 `HAS_IR_RX`를 그대로 안 씀). 안방은
  수신 모듈이 배선 자체가 안 돼 있어서 원래 해당 없음.

## 스케줄/규칙 (Schedule.h)

- 인버터 에어컨은 목표 온도를 맞추려고 전원을 껐다 켰다 반복하면 비효율적이다
  (압축기 재시동 손실, 인버터 본연의 저속 유지 기능을 무력화). 그래서 매일
  스케줄의 "켜기"와 규칙의 켜기 액션에는 목표 온도를 같이 지정할 수 있다
  (`sched/on/07:00/24`, `rule/add/on:24/...`) — 켜둔 채 온도만 정확히 맞추는 쪽을
  기본으로 쓸 것, 온도 조건으로 on/off를 반복시키는 규칙은 지양 (2026-07-24).
- **`Rule`/`DailyRule` 구조체에 필드를 추가하면 기존에 저장된 규칙이 초기화된다.**
  NVS에 `sizeof(rules)` 길이로 통째로 저장/로드하는데(`Schedule.cpp`의
  `saveRules`/`load`), 구조체 크기가 바뀌면 길이 비교가 실패해서 그냥 빈 슬롯으로
  리셋된다. 마이그레이션 코드는 일부러 안 짬(규칙 몇 개 안 되니 재입력이 더 빠름) —
  구조체 필드를 또 추가할 땐 이 점을 미리 공지할 것.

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
pio run                                                      # 전체 환경 빌드
pio run -e esp32-s3-bedroom -t upload --upload-port COM7     # 안방 (수동 리셋 필요할 수 있음)
pio run -e esp32-c3-livingroom -t upload --upload-port COM8  # 거실 (포트는 pio device list로 재확인)
```

Arduino IDE로 안방 빌드 시: Board=ESP32S3 Dev Module, USB CDC On Boot=Enabled,
Flash Size=4MB, Partition Scheme=Huge APP.

## Git/저장소 관리

- **히스토리에서 파일을 완전히 빼려고 `git filter-branch` 등으로 재작성한 뒤 백업
  참조(`refs/original/*`)를 지우고 `git gc --prune=now`를 돌리면, 그 파일의 로컬
  워킹카피 자체도 함께 사라질 수 있다.** filter-branch가 재작성된 새 트리로 워킹
  디렉터리를 다시 체크아웃하는데, 그 트리엔 문제의 파일이 없으니 디스크에서도
  지워지고, 뒤이은 aggressive gc가 그 blob마저 영구 삭제한다. "git 추적에서만 빼고
  로컬 파일은 남기기"가 목적이면, gc 돌리기 **전에** 파일을 저장소 밖으로 따로
  복사해둘 것. `plan.md`가 이 순서를 안 지켜서 실제로 유실됐다(2026-07-24).
- `plan.md`는 이제 git 히스토리 전체와 로컬 디스크에서 사라졌다 — 위 사고의 결과이며
  복구 시도(VS Code 로컬 히스토리 등)도 실패함. 이 프로젝트의 설계 이력은 지금부턴
  git 커밋 로그 + `README.md` + 이 파일이 전부다.

## 향후 계획

- 거실은 정품 ESP32-C3 SuperMini로 교체 완료(2026-08-03). 안방도 통일 예정 (현
  SuperMini 클론은 리셋이 번거로움) - 아직 미착수.
- OTA/Home Assistant/IR 학습은 의도적으로 보류 중 — 멋대로 추가하지 말 것.
