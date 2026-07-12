# LG AC Remote - ESP32 Prototype

## 폴더 구조

```
remote_control/
├── platformio.ini         # PlatformIO 프로젝트 설정
├── data/
│   └── index.html         # 웹 UI (Build Filesystem Image로 업로드)
└── src/
    ├── secrets.h          # WiFi SSID/PW (Git 미추적)
    ├── Config.h           # GPIO/상수
    ├── LgAc.h/.cpp        # LG AC IR 제어
    └── main.cpp           # WiFi + HTTP 서버
```

## 준비

1. `src/secrets.h`에 실제 WiFi 정보 입력 (secrets.example.h 참고)
2. VS Code + PlatformIO 플러그인에서 프로젝트 열기
3. `data/` 폴더를 ESP32에 업로드: PlatformIO → Project Tasks → Upload Filesystem Image
4. Build & Upload

## 엔드포인트

| Method | Path | 설명 |
|--------|------|------|
| GET | `/power/on` | 전원 켜기 |
| GET | `/power/off` | 전원 끄기 |
| GET | `/mode/cool` | 냉방 |
| GET | `/mode/dry` | 제습 |
| GET | `/mode/fan` | 송풍 |
| GET | `/mode/auto` | 자동 |
| GET | `/temp/{value}` | 온도 설정 (예: `/temp/24`) |
| GET | `/status` | 마지막 상태 JSON |
| GET | `/` | 웹 UI |

## 개발 팁

- IR 수신 테스트 시 `LgAc::enableReceiver(true)` 호출 후 리모컨 버튼 눌러 캡처
- ESP32 IP가 변하지 않도록 공유기에서 고정 IP 또는 mDNS `esp32-ac.local` 사용
