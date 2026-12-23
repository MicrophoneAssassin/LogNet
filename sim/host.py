"""Run LogNet on this PC: serves web/ and connects browsers to the C++ core.

    uv run python sim/host.py

Saves live in .sim-data/. Stop with Ctrl+C; games carry on after a restart.

To see what a night away does to Bobtown, jump ahead by some hours:

    curl -X POST "http://localhost:8045/skip?hours=8"
"""

import argparse
import asyncio
import contextlib
import hashlib
import itertools
import json
import subprocess
import sys
from pathlib import Path

from aiohttp import WSCloseCode, WSMsgType, web

ROOT = Path(__file__).resolve().parent.parent
WEB = ROOT / "web"
PROGRAM = ROOT / ".pio" / "build" / "sim" / ("program.exe" if sys.platform == "win32" else "program")

MAX_CLIENTS = 8  # same limit as the board's Wi-Fi
MAX_MESSAGE = 16384
MAX_QUEUED = 32
MAX_LINE = 1024 * 1024  # one message from the core
TICK_SECONDS = 0.1  # how often the core can let a bot move


class Core:
    """The C++ program, plus one outgoing queue per connected browser."""

    def __init__(self, process):
        self.process = process
        self.queues = {}
        self.ids = itertools.count(1)

    def tell(self, **message):
        self.process.stdin.write(json.dumps(message).encode() + b"\n")

    def open(self, address):
        client = next(self.ids)
        self.queues[client] = asyncio.Queue(MAX_QUEUED)
        self.tell(t="open", c=client, a=address)
        return client

    def close(self, client):
        self.queues.pop(client, None)
        self.tell(t="close", c=client)

    async def read_forever(self):
        async for line in self.process.stdout:
            message = json.loads(line)
            queue = self.queues.get(message["c"])
            if queue is None:
                continue
            if queue.full():
                # Skipping a message could hide the latest room or notes, so
                # drop the connection. The browser gets everything afresh when
                # it reconnects.
                del self.queues[message["c"]]
                while not queue.empty():
                    queue.get_nowait()
                queue.put_nowait(None)
            else:
                queue.put_nowait(message["d"])

    async def tick_forever(self, speed):
        while self.process.returncode is None:
            self.tell(t="tick")
            await asyncio.sleep(TICK_SECONDS / speed)


CORE = web.AppKey("core", Core)
DATA = web.AppKey("data", Path)
SPEED = web.AppKey("speed", int)
SOCKETS = web.AppKey("sockets", set)


async def websocket(request):
    core = request.app[CORE]
    sockets = request.app[SOCKETS]
    if len(sockets) >= MAX_CLIENTS:
        raise web.HTTPServiceUnavailable(text="LogNet is full")

    ws = web.WebSocketResponse(max_msg_size=MAX_MESSAGE, heartbeat=15)
    sockets.add(ws)
    client = None
    sender = None
    try:
        await ws.prepare(request)
        client = core.open(request.remote or "")
        queue = core.queues[client]

        async def send_forever():
            with contextlib.suppress(ConnectionError):
                while (text := await queue.get()) is not None:
                    await ws.send_str(text)
                await ws.close(code=WSCloseCode.TRY_AGAIN_LATER)

        sender = asyncio.create_task(send_forever())
        async for message in ws:
            if message.type == WSMsgType.TEXT:
                core.tell(t="msg", c=client, d=message.data)
    finally:
        sockets.discard(ws)
        if sender:
            sender.cancel()
        if client is not None:
            core.close(client)
    return ws


async def skip(request):
    try:
        minutes = round(float(request.query["hours"]) * 60)
    except (KeyError, ValueError, OverflowError):
        minutes = 0
    if not 0 < minutes <= 7 * 24 * 60:
        raise web.HTTPBadRequest(text="Use ?hours= with a number up to 168")
    request.app[CORE].tell(t="skip", m=minutes)
    return web.Response(text=f"Skipped {minutes} minutes\n")


async def index(_request):
    return web.FileResponse(WEB / "index.html")


async def no_cache(_request, response):
    response.headers["Cache-Control"] = "no-store"


def web_version():
    """Changes when any web file does, as on the board."""
    digest = hashlib.sha1()
    for path in sorted(WEB.rglob("*")):
        if path.is_file():
            digest.update(path.relative_to(WEB).as_posix().encode() + path.read_bytes())
    return digest.hexdigest()[:8]


async def run_core(app):
    process = await asyncio.create_subprocess_exec(
        str(PROGRAM),
        str(app[DATA]),
        str(app[SPEED]),
        web_version(),
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        limit=MAX_LINE,
    )
    core = app[CORE] = Core(process)
    reader = asyncio.create_task(core.read_forever())
    ticker = asyncio.create_task(core.tick_forever(app[SPEED]))
    yield
    ticker.cancel()
    process.stdin.close()  # the core exits when its input ends
    await process.wait()
    await reader


async def close_sockets(app):
    for ws in set(app[SOCKETS]):
        await ws.close(code=WSCloseCode.GOING_AWAY, message=b"restarting")


def make_app(data, speed):
    app = web.Application()
    app[DATA] = data
    app[SPEED] = speed
    app[SOCKETS] = set()
    app.cleanup_ctx.append(run_core)
    app.on_shutdown.append(close_sockets)
    app.on_response_prepare.append(no_cache)
    app.router.add_get("/ws", websocket)
    app.router.add_post("/skip", skip)
    app.router.add_get("/", index)
    app.router.add_static("/", WEB)
    return app


def build():
    command = [sys.executable, "-m", "platformio", "run", "-e", "sim", "-s"]
    if subprocess.run(command, cwd=ROOT).returncode:
        sys.exit("The core did not build.")


def main():
    parser = argparse.ArgumentParser(description="LogNet PC simulator")
    parser.add_argument("--port", type=int, default=8045)
    parser.add_argument("--data", type=Path, default=ROOT / ".sim-data", help="save folder")
    parser.add_argument("--lan", action="store_true", help="let phones on your Wi-Fi connect")
    parser.add_argument("--speed", type=int, default=1, help="run time this many times faster")
    parser.add_argument("--no-build", action="store_true", help="use the last build as is")
    args = parser.parse_args()

    if not args.no_build:
        build()
    url = f"http://localhost:{args.port}/"
    print(f"LogNet simulator\n  player 1: {url}\n  player 2: {url}?player=2", flush=True)
    web.run_app(
        make_app(args.data, args.speed),
        host="0.0.0.0" if args.lan else "127.0.0.1",
        port=args.port,
        print=None,
    )


if __name__ == "__main__":
    main()
