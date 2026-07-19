#pragma once

// 이 파일을 secrets.h로 복사한 후 실제 WiFi 정보를 입력하세요.
// secrets.h는 Git에 업로드되지 않습니다.

#ifndef WIFI_SSID
#define WIFI_SSID  "YOUR_WIFI_SSID"
#define WIFI_PASS  "YOUR_WIFI_PASSWORD"
#endif

// 클라우드 MQTT 브로커 (예: HiveMQ Cloud Serverless free tier)
#ifndef MQTT_HOST
#define MQTT_HOST  "YOUR_CLUSTER_ID.s1.eu.hivemq.cloud"
#define MQTT_USER  "YOUR_MQTT_USERNAME"
#define MQTT_PASS  "YOUR_MQTT_PASSWORD"
#endif
