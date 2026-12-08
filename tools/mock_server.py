#!/usr/bin/env python3
"""Servidor simulado del cronómetro para desarrollar la web sin el ESP32.

Sirve firmware/data/ y un WebSocket /ws que habla el mismo protocolo que el
firmware (docs/websocket-protocol.md): RSSI sintético con pasadas periódicas,
eventos start/lap y mensajes de configuración/manga.

    pip install aiohttp
    python tools/mock_server.py      # → http://localhost:8080
"""
import asyncio
import json
import math
import random
from pathlib import Path

from aiohttp import web

DATA = Path(__file__).resolve().parent.parent / "firmware" / "data"

state = {"enter": 1500, "exit": 1350, "minLap": 2500, "exitDelay": 200, "heat": 1}
clients: set[web.WebSocketResponse] = set()


def config_msg():
    return json.dumps({"type": "config", **state})


async def broadcast(msg: str):
    for ws in list(clients):
        try:
            await ws.send_str(msg)
        except ConnectionResetError:
            clients.discard(ws)


async def ws_handler(request):
    ws = web.WebSocketResponse()
    await ws.prepare(request)
    clients.add(ws)
    await ws.send_str(config_msg())
    async for m in ws:
        data = json.loads(m.data)
        action = data.get("action")
        if action == "config":
            for k in ("enter", "exit", "minLap", "exitDelay"):
                if k in data:
                    state[k] = int(data[k])
            await broadcast(config_msg())
        elif action in ("next_heat", "reset_all"):
            state["heat"] = 1 if action == "reset_all" else state["heat"] + 1
            sim["lap"], sim["started"] = 0, False
            await broadcast(json.dumps({"type": "heat", "heat": state["heat"], "clear": action == "reset_all"}))
    clients.discard(ws)
    return ws


sim = {"lap": 0, "started": False}


async def simulator():
    t = 0.0
    next_pass = 2.0
    last_pass = None
    while True:
        await asyncio.sleep(0.06)
        t += 0.06
        d = t - next_pass
        rssi = 1000 + random.gauss(0, 15) + 700 * math.exp(-(d / 0.12) ** 2)
        await broadcast(json.dumps({"type": "rssi", "v": int(rssi)}))
        if d > 0.4:
            peak = int(1650 + random.gauss(0, 40))
            if not sim["started"]:
                sim["started"] = True
                await broadcast(json.dumps({"type": "start", "peak": peak}))
            else:
                sim["lap"] += 1
                ms = int((next_pass - last_pass) * 1000)
                await broadcast(json.dumps({"type": "lap", "lap": sim["lap"], "ms": ms, "peak": peak}))
            last_pass = next_pass
            next_pass += random.uniform(4.0, 7.0)


async def index(_):
    return web.FileResponse(DATA / "index.html")


async def main(port=8080):
    app = web.Application()
    app.router.add_get("/ws", ws_handler)
    app.router.add_get("/", index)
    app.router.add_static("/", DATA)
    runner = web.AppRunner(app)
    await runner.setup()
    await web.TCPSite(runner, "0.0.0.0", port).start()
    print(f"Mock lap timer → http://localhost:{port}")
    await simulator()


if __name__ == "__main__":
    asyncio.run(main())
