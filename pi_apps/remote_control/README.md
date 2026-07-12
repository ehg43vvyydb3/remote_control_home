# Pi Tailscale Proxy

ESP32 AC HTTP API를 Tailscale 네트워크 안에서 그대로 프록시합니다.

## 설치

Pi에서 다음 명령 실행:

```bash
ssh pi
mkdir -p ~/apps/remote_control
cd ~/apps/remote_control
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
```

`env.example`을 `.env`로 복사하고 필요 시 수정:

```bash
cp env.example .env
# ESP32_BASE_URL=http://esp32-ac.local
```

## 실행

개발/테스트:
```bash
./run.sh
```

## systemd 등록 (상시 구동)

```bash
chmod +x install_service.sh
./install_service.sh
```

로그 확인:

```bash
sudo journalctl -u remote_control.service -f
```

## 접근

Tailscale이 설치된 폰에서 웹 브라우저:
- Pi의 Tailscale IP: `http://<pi-tailscale-ip>:8000/`
- API 예시: `http://<pi-tailscale-ip>:8000/power/on`
