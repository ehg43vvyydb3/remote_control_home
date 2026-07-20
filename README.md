# LG 휘센 에어컨 Wi/IR 리모컨 (ESP32-S3 프로토타입)

> 1차 목표: LG 휘센 2in1 에어컨(LM-Q230TSUF / 리모컨 6711A20070P)를 Wi-Fi로 제어

## 프로젝트 구조

```
.
├── plan.md                       # 개발 계획서
├── README.md                     # 이 파일
├── .gitignore                    # secrets.h 추적 방지
│
├── remote_control/               # ESP32-S3 펌웨어 + 웹 UI
│   ├── platformio.ini
│   ├── data/index.html          # 웹 UI (LittleFS 업로드 대상)
│   └── src/
│       ├── secrets.h            # WiFi SSID/PW (직접 편집)
│       ├── secrets.example.h    # secrets.h 템플릿
│       ├── Config.h             # GPIO/상수
│       ├── LgAc.h/.cpp         # LG AC IR 송수신 래퍼
│       └── main.cpp             # WiFi + HTTP 서버
│
└── pi_apps/remote_control/       # (폐기 예정) 구 Raspberry Pi Tailscale 프록시 —
    └── ...                      # Pi가 작업실로 이동하며 클라우드 MQTT 방식으로 대체됨
```

## 하드웨어 준비

| 부품 | GPIO | 전원 |
|---|---|---|
| IR 송신 모듈 (드라이버 내장, 1W) | GPIO4 | **3V3** (5Vin 핀은 USB 급전 시 전압 없음 — plan.md 4장 참고) |
| IR 수신 모듈 (개발/캡처용) | GPIO5 | 3V3 |
| DHT11 온습도 모듈 | GPIO6 | 3V3 |

## 빌드 및 업로드

1. `remote_control/src/secrets.h`에 WiFi 정보 입력 (또는 secrets.example.h 참고)
2. PlatformIO로 `remote_control` 폴더 열기
3. `data/` 폴더를 LittleFS 이미지로 업로드: PlatformIO → Upload Filesystem Image
4. Build & Upload

## API

| Method | Path | 설명 |
|---|---|---|
| GET | `/power/on` | 전원 켜기 |
| GET | `/power/off` | 전원 끄기 |
| GET | `/mode/cool` | 냉방 |
| GET | `/mode/dry` | 제습 |
| GET | `/mode/fan` | 송풍 |
| GET | `/mode/auto` | 자동 |
| GET | `/fan/{low\|mid\|high\|auto}` | 바람 세기 (약/중/강/자동) |
| GET | `/temp/{value}` | 온도 설정 (예: `/temp/24`) |
| GET | `/sched/{on\|off}/{HH:MM\|clear}` | 매일 켜기/끄기 시각 설정·해제 |
| GET | `/timer/{on\|off}/{minutes}` | N분 후 켜기/끄기 타이머 |
| GET | `/timer/cancel` | 타이머 취소 |
| GET | `/status` | 마지막 상태 JSON (온습도·스케줄 포함) |
| GET | `/` | 웹 UI |

MQTT 원격 경로도 동일한 명령 문자열을 사용한다 (`ac/lgac1/cmd`에 `power/on`,
`fan/high`, `sched/on/07:00` 형태로 발행).

## 원격 접근 (클라우드 MQTT, Pi 프록시 대체)

Pi가 작업실로 이동해 집에 상시 중계 기기가 없어짐에 따라, 외출 중 제어는 ESP32가
클라우드 MQTT 브로커에 아웃바운드 TLS로 상시 구독하는 방식으로 전환한다. 자세한 설계는
`plan.md` 10장 참고. 집 안 제어(로컬 HTTP API)는 그대로 유지.

## 개발 체크리스트

- [ ] IR 수신 테스트로 6711A20070P 신호 캡처
- [ ] IR 송신 테스트로 에어컨 반응 확인
- [ ] `/status` 및 웹 UI 연동 확인
- [ ] mDNS `esp32-ac.local` 동작 확인
- [ ] 클라우드 MQTT 브로커 연동 및 외부망 제어 테스트
