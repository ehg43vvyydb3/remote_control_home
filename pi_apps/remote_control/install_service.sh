#!/bin/bash
# systemd 서비스 설치 (Pi에서 실행)
set -e

cd "$(dirname "$0")"

sudo cp remote_control.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable remote_control.service
sudo systemctl restart remote_control.service

sleep 1
systemctl status remote_control.service --no-pager
