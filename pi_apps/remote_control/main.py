#!/usr/bin/env python3
"""
Pi Tailscale 프록시 - LG AC ESP32 HTTP API를 그대로 노출
집 안: http://esp32-ac.local 직접 접근
외출: http://<pi-tailscale-ip>:8000/... 으로 동일 경로 접근
"""

from __future__ import annotations

import os
from contextlib import asynccontextmanager

import httpx
from fastapi import FastAPI, HTTPException, Request
from fastapi.responses import Response

# ESP32 주소: 환경변수, mDNS 기본값, 또는 고정 IP
ESP32_BASE_URL = os.getenv("ESP32_BASE_URL", "http://esp32-ac.local").rstrip('/')
PROXY_PORT = int(os.getenv("PROXY_PORT", "8000"))
TIMEOUT = httpx.Timeout(connect=3.0, read=10.0)


def _full_url(path: str) -> str:
    return f"{ESP32_BASE_URL}/{path.lstrip('/')}"


@asynccontextmanager
async def lifespan(app: FastAPI):
    app.state.client = httpx.AsyncClient(timeout=TIMEOUT)
    yield
    await app.state.client.aclose()


app = FastAPI(
    title="LG AC Proxy",
    description="ESP32 AC HTTP API를 Tailscale 네트워크 안에서 프록시",
    version="0.1.0",
    lifespan=lifespan,
)


@app.get("/health")
async def health():
    return {"status": "ok", "esp32_base": ESP32_BASE_URL}


@app.api_route("/{path:path}", methods=["GET", "POST"])
async def proxy_all(request: Request, path: str):
    """ESP32 API 경로를 그대로 프록시"""
    client: httpx.AsyncClient = request.app.state.client

    target_url = _full_url(path) if path else ESP32_BASE_URL + "/"

    try:
        if request.query_params:
            target_url += "?" + str(request.query_params)

        method = request.method
        headers = {}
        body = await request.body() if method == "POST" else b""

        response = await client.request(
            method=method,
            url=target_url,
            headers=headers,
            content=body,
            follow_redirects=True,
        )

        return Response(
            content=response.content,
            status_code=response.status_code,
            media_type=response.headers.get("content-type", "application/octet-stream"),
        )

    except httpx.ConnectError as exc:
        raise HTTPException(status_code=502, detail=f"ESP32 연결 실패: {exc}")
    except Exception as exc:
        raise HTTPException(status_code=500, detail=str(exc))


if __name__ == "__main__":
    import uvicorn

    print(f"[PROXY] ESP32_BASE_URL={ESP32_BASE_URL}, port={PROXY_PORT}")
    uvicorn.run(app, host="0.0.0.0", port=PROXY_PORT)
