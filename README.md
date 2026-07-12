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
└── pi_apps/remote_control/       # Raspberry Pi Tailscale 프록시
    ├── env.example              # 환경변수 템플릿
    ├── main.py                  # FastAPI 프록시
    ├── requirements.txt
    ├── run.sh                   # 개발 실행
    ├── remote_control.service   # systemd 서비스 파일
    ├── install_service.sh
    └── README.md
```

## 하드웨어 준비

| 부품 | GPIO |
|---|---|
| IR 송신 모듈 (드라이버 내장) | GPIO4 |
| IR 수신 모듈 (개발/캡처용) | GPIO5 |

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
| GET | `/temp/{value}` | 온도 설정 (예: `/temp/24`) |
| GET | `/status` | 마지막 상태 JSON |
| GET | `/` | 웹 UI |

## 원격 접근 (Tailscale)

1. Pi에 Tailscale 설치, 상시 구동
2. Pi에서 `pi_apps/remote_control/` 설정 후 systemd 등록
3. 휴대폰 Tailscale 연결
4. 브라우저에서 `http://<pi-tailscale-ip>:8000/` 접속

## 개발 체크리스트

- [ ] IR 수신 테스트로 6711A20070P 신호 캡처
- [ ] IR 송신 테스트로 에어컨 반응 확인
- [ ] `/status` 및 웹 UI 연동 확인
- [ ] mDNS `esp32-ac.local` 동작 확인
- [ ] Tailscale 외부망 접속 테스트
