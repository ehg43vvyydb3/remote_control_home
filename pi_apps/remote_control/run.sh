#!/bin/bash
# Pi에서 개발/테스트용 또는 systemd 실행용
set -e

cd "$(dirname "$0")"

# 가상환경이 있으면 사용
if [ -d "venv" ]; then
    source venv/bin/activate
fi

python -m uvicorn main:app --host 0.0.0.0 --port "${PROXY_PORT:-8000}" --reload
