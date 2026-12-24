"""Play games in a hidden browser and look for trouble.

    uv run python tools/try_games.py              every game
    uv run python tools/try_games.py cribbage     only these; Bobtown's are "shop", "camp", "dungeon" and "journal"

Each game is played to the end twice, against a bot and between two tabs, by
pressing random buttons at phone size. Two random players can take forever, so
in a long game the first one leaves, watches, and a bot takes the seat. It fails on a script error, sideways
scrolling, a button with no name, missing help, or a game that never ends.
Bobtown's pages never end, so two tabs use them at random for a day and a half
of trip time instead. It also tries other screen widths, and checks each page is small enough for the board.
.pio/try/<game>.png then shows the game in three themes, its end and its help,
so the look can be checked at a glance.

Needs Chrome or Edge. Time runs faster than normal, and the saves are temporary.
"""

import asyncio
import base64
import os
import re
import shutil
import socket
import sys
import tempfile
import time
from pathlib import Path

import aiohttp

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / ".pio" / "try"
WIDTH, HEIGHT = 375, 812
SPEED = 20
WIDTHS = [320, 430, 560]  # other screens each game has to fit: small phone, big phone, the widest the hub gets
SIZE_LIMIT = 32 * 1024  # bytes for one game's page, as the board stores and serves them all
TOWN = ["shop", "camp", "dungeon", "journal"]  # Bobtown's pages, in web/world
TOWN_SIZE_LIMIT = 224 * 1024  # for each, with what they share
TOWN_SPEED = 5  # slower, as a cast is lost after a while
DUNGEON_SPEED = 20  # nothing there needs quick fingers, and a delve is long
TOWN_ROUNDS = {"shop": 24, "camp": 24, "dungeon": 45, "journal": 8}  # of presses, a second each
TOWN_SKIP = 4  # rounds between skips. More often, and no cast would last
TOWN_HOURS = 6  # for each skip
TIME_LIMIT = 60  # seconds for one playthrough
LEAVE_AFTER = 8  # seconds before a bot takes over from the first of two players
AT_ONCE = max(1, min(6, (os.cpu_count() or 4) // 4))  # playthroughs

# Runs before the page's own scripts, so its double-tap guard keeps the same pace.
def faster(speed):
    return f"const now = performance.now.bind(performance); performance.now = () => now() * {speed};"

HELPERS = """
  const wait = (ms) => new Promise((done) => setTimeout(done, ms));
  const until = async (find) => { for (let i = 0; i < 200; i++) { const found = find(); if (found) return found; await wait(25); } throw new Error("Timed out: " + find); };
  const named = (text) => () => [...document.querySelectorAll("main button")].find((b) => b.textContent === text && !b.disabled && b.offsetParent);
"""

SIT = HELPERS + """
  const form = await until(() => document.querySelector("#join:not([hidden])"));
  form.querySelector("input").value = NAME;
  form.querySelector("button").click();
  await until(() => document.querySelector(".game-card"));
  location.hash = "#game/" + GAME;
  (await until(named("Sit here"))).click();
  await until(named("Leave"));
  if (BOT) (await until(named("Add bot"))).click();
"""

SWAP_FIRST = f"{HELPERS}(await until(named('Leave'))).click(); await until(named('Sit here'));"
SWAP_SECOND = f"{HELPERS}(await until(named('Add bot'))).click();"

# Clears the table once the game is over, for everyone there.
CLEAR = f"{HELPERS}(await until(named('Clear table'))).click(); (await until(() => document.querySelector('#ask[open] #ask-yes'))).click();"
CLEARED = f"{HELPERS}await until(named('Sit here'));"

# Random presses for half a second, or until PRESSES of them. Reports how many,
# any trouble, and whether the game is over.
PLAY = """
  const wait = (ms) => new Promise((done) => setTimeout(done, ms));
  const main = document.querySelector("main");
  const trouble = new Set();
  let pressed = 0, over = false;
  const end = Date.now() + 500;
  while (Date.now() < end && pressed < PRESSES && !over) {
    const buttons = [...document.querySelectorAll(".table > div:not(.buttons) button")];
    if (main.scrollWidth > main.clientWidth) trouble.add("scrolls sideways");
    for (const b of buttons) if (!(b.getAttribute("aria-label") || b.textContent).trim()) trouble.add("a button has no name");
    let free = buttons.filter((b) => !b.disabled && b.offsetParent);
    // Mostly get on with the turn, rather than pick and unpick cards or dice.
    const moves = free.filter((b) => !b.hasAttribute("aria-pressed"));
    const picked = free.filter((b) => b.getAttribute("aria-pressed") === "true");
    if (moves.length && Math.random() < 0.7) free = moves;
    // Picks that allow no move may be a dead end, so often take one back.
    else if (!moves.length && picked.length && Math.random() < 0.5) free = picked;
    const choice = free[Math.floor(Math.random() * free.length)];
    if (choice) { choice.click(); pressed++; }
    // Picking stays on the page; anything else waits for the server.
    await wait(choice?.hasAttribute("aria-pressed") ? 1 : 20);
    over = [...document.querySelectorAll(".table > .buttons button")].some((b) => b.textContent === "Play again");
  }
  return { pressed, over, trouble: [...trouble], status: document.querySelector("#status").textContent };
"""

VISIT = HELPERS + """
  const form = await until(() => document.querySelector("#join:not([hidden])"));
  form.querySelector("input").value = NAME;
  form.querySelector("button").click();
  await until(() => document.querySelector(".game-card"));
  location.hash = "#" + PAGE;
  await until(() => document.querySelector(".bob:not([hidden]) .bob-board strong")?.textContent);
  await wait(200);
"""

# Random presses for a second. Holds the reel while the fish rests, as a person
# would, and answers the question before a big purchase.
USE = """
  const wait = (ms) => new Promise((done) => setTimeout(done, ms));
  const main = document.querySelector("main");
  const trouble = new Set();
  let pressed = 0;
  const end = Date.now() + 1000;
  const shown = (b) => !b.disabled && b.offsetParent;
  while (Date.now() < end) {
    // The first delve's end stays until there is a picture of it.
    if (!window.sawEnd && document.querySelector(".bob[data-phase=over]:not([hidden])")) break;
    if (main.scrollWidth > main.clientWidth) trouble.add("scrolls sideways");
    const sheet = document.querySelector(".shop-sheet");
    if (["asked", "waiting", "reeling", "sent"].includes(sheet?.dataset.phase) && sheet.offsetParent) {
      const down = !sheet.matches(".running, .red");
      sheet.querySelector(".shop-hold").dispatchEvent(new PointerEvent(down ? "pointerdown" : "pointerup", { bubbles: true, cancelable: true }));
      await wait(5);
      continue;
    }
    const asking = document.querySelector("#ask[open]");
    const signs = PAGE === "shop" ? ", .bob-signs [href^='#shop']" : ""; // the ones that stay on this page
    const buttons = [...(asking ?? document.querySelector(".bob:not([hidden])")).querySelectorAll("button" + signs)];
    for (const b of buttons) if (!(b.getAttribute("aria-label") || b.textContent).trim()) trouble.add("a button has no name");
    const free = buttons.filter(shown);
    const cast = free.filter((b) => b.matches(".shop-cast"));
    // Leaving the woods, taking over heroes and following links aren't getting on with it.
    const on = PAGE === "dungeon" ? free.filter((b) => asking || !/^(Leave|Take over|Remove|Go home)/.test(b.textContent)) : free;
    // A pick can be changed until everyone has one, but the bots wait for changes.
    if (PAGE === "dungeon" && !asking && document.querySelector(".bob .picked")?.offsetParent && Math.random() < 0.97) { await wait(20); continue; }
    const from = cast.length && Math.random() < 0.3 ? cast : on;
    const choice = from[Math.floor(Math.random() * from.length)];
    if (choice) { choice.click(); pressed++; }
    await wait(20);
  }
  return { pressed, trouble: [...trouble], phase: document.querySelector(".bob:not([hidden])").dataset.phase, text: document.querySelector(".bob:not([hidden])").innerText };
"""

HELP = """
  const help = document.querySelector(".help");
  help.open = true;
  help.scrollIntoView();
  await new Promise((done) => setTimeout(done, 50));
  const main = document.querySelector("main");
  return { words: help.lastElementChild.textContent.trim().length, wide: main.scrollWidth > main.clientWidth };
"""


def find_browser():
    names = ["chrome", "google-chrome", "chromium", "chromium-browser", "msedge"]
    places = [shutil.which(name) for name in names]
    for base in ("PROGRAMFILES", "PROGRAMFILES(X86)", "LOCALAPPDATA"):
        for app in ("Google/Chrome", "Microsoft/Edge"):
            exe = "chrome.exe" if "Chrome" in app else "msedge.exe"
            places.append(str(Path(os.environ.get(base, "/none"), app, "Application", exe)))
    places.append("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
    return next((place for place in places if place and Path(place).exists()), None)


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class Tab:
    """One browser tab, driven over the DevTools protocol."""

    async def open(self, http, browser, url, width=WIDTH, height=HEIGHT, speed=SPEED):
        async with http.put(f"{browser}/json/new?about:blank") as reply:
            self.info = await reply.json()
        self.ws = await http.ws_connect(self.info["webSocketDebuggerUrl"], max_msg_size=0)
        self.http, self.browser, self.last, self.errors = http, browser, 0, []
        await self.call("Runtime.enable")
        await self.call("Log.enable")
        await self.call("Page.enable")
        await self.call("Page.addScriptToEvaluateOnNewDocument", source=faster(speed))
        await self.resize(width, height)
        await self.call("Page.navigate", url=url)
        return self

    async def call(self, method, **params):
        self.last += 1
        await self.ws.send_json({"id": self.last, "method": method, "params": params})
        while True:
            message = await self.ws.receive_json()
            details = message.get("params", {})
            if message.get("method") == "Runtime.exceptionThrown":
                error = details["exceptionDetails"]
                self.errors.append(error.get("exception", {}).get("description", error["text"]))
            elif message.get("method") == "Log.entryAdded" and details["entry"]["level"] == "error":
                self.errors.append(f"{details['entry']['text']} {details['entry'].get('url', '')}")
            elif message.get("method") == "Runtime.consoleAPICalled" and details["type"] == "error":
                self.errors.append(" ".join(str(a.get("value", a.get("description"))) for a in details["args"]))
            if message.get("id") == self.last:
                if "error" in message:
                    raise RuntimeError(f"{method}: {message['error']['message']}")
                return message["result"]

    async def run(self, script):
        result = await self.call("Runtime.evaluate", expression=f"(async () => {{{script}}})()", awaitPromise=True, returnByValue=True)
        if "exceptionDetails" in result:
            raise RuntimeError(result["exceptionDetails"].get("exception", {}).get("description", "script failed"))
        return result["result"].get("value")

    async def resize(self, width, height):
        await self.call("Emulation.setDeviceMetricsOverride", width=width, height=height, deviceScaleFactor=1, mobile=False)

    async def picture(self):
        return (await self.call("Page.captureScreenshot", format="png"))["data"]

    async def close(self):
        await self.ws.close()
        async with self.http.get(f"{self.browser}/json/close/{self.info['id']}"):
            pass


async def three_themes(tab):
    pictures = []
    for theme, night in (("campfire", False), ("desktop", False), ("campfire", True)):
        await tab.run(f"document.body.dataset.theme = '{theme}'; document.body.classList.toggle('night-mode', {str(night).lower()})")
        pictures.append(await tab.picture())
    await tab.run("document.body.classList.remove('night-mode')")
    return pictures


async def other_widths(tab):
    """Looks for sideways scrolling on smaller and bigger screens."""
    trouble = set()
    for width in WIDTHS:
        await tab.resize(width, HEIGHT)
        if await tab.run("const main = document.querySelector('main'); return main.scrollWidth > main.clientWidth"):
            trouble.add(f"scrolls sideways at {width} px")
    await tab.resize(WIDTH, HEIGHT)
    return trouble


def page_trouble(game):
    """Whether the page's files suit the board: small, and drawn rather than pictures."""
    if game in TOWN:
        folder, limit = ROOT / "web" / "world", TOWN_SIZE_LIMIT
    else:
        folder, limit = ROOT / "web" / "games" / game, SIZE_LIMIT
    files = [path for path in folder.rglob("*") if path.is_file()]
    size = sum(path.stat().st_size for path in files)
    trouble = {f"{path.name}: only .js and .css files, so draw it with CSS or SVG" for path in files if path.suffix not in (".js", ".css")}
    if size > limit:
        trouble.add(f"the page is {size} bytes, over the limit of {limit}")
    return trouble


async def start_sim(http, folder, speed):
    port = free_port()
    sim = await asyncio.create_subprocess_exec(
        sys.executable, str(ROOT / "sim" / "host.py"), "--no-build", "--port", str(port),
        "--data", str(folder), "--speed", str(speed),
        stdout=asyncio.subprocess.DEVNULL, stderr=asyncio.subprocess.DEVNULL)
    for _ in range(200):
        try:
            async with http.get(f"http://localhost:{port}/"):
                break
        except aiohttp.ClientError:
            await asyncio.sleep(0.05)
    return sim, port


async def visit(http, browser, page, folder):
    """Two people use a page of Bobtown. Returns what went wrong, and pictures."""
    speed = DUNGEON_SPEED if page == "dungeon" else TOWN_SPEED
    sim, port = await start_sim(http, folder / page, speed)
    tabs, trouble, pictures, pressed = [], page_trouble(page), [], 0
    try:
        for number, name in enumerate(["Ann", "Bobby"], 1):
            tab = await Tab().open(http, browser, f"http://localhost:{port}/?player={number}", speed=speed)
            tabs.append(tab)
            await tab.run(f"const NAME = '{name}', PAGE = '{page}';{VISIT}")
            # Only the tab in front is drawn, so the others get no frames.
            await tab.run("window.requestAnimationFrame = (draw) => setTimeout(() => draw(performance.now()), 16); window.cancelAnimationFrame = clearTimeout")
        seen = {}  # a picture of each part of a delve
        if page == "dungeon":
            await tabs[0].run(f"{HELPERS}(await until(named('Mage'))).click(); (await until(named('Join'))).click(); (await until(named('Hire a hand'))).click(); await wait(200)")
            await tabs[1].run(f"{HELPERS}(await until(named('Scout'))).click(); (await until(named('Join'))).click(); await wait(200)")
            await tabs[0].run(f"{HELPERS}(await until(named('Into the woods'))).click(); await until(() => document.querySelector('.bob[data-phase=path]'))")
        for round in range(TOWN_ROUNDS[page]):
            phase = await tabs[0].run("return document.querySelector('.bob:not([hidden])').dataset.phase")
            if phase and phase not in seen:
                await tabs[0].call("Page.bringToFront")
                await tabs[0].run("document.querySelector('main').scrollTop = 0")
                seen[phase] = await tabs[0].picture()
                if phase == "over":
                    await asyncio.gather(*(tab.run("window.sawEnd = true") for tab in tabs))
            for report in await asyncio.gather(*(tab.run(f"const PAGE = '{page}';{USE}") for tab in tabs)):
                pressed += report["pressed"]
                trouble.update(report["trouble"])
                trouble.update(f'shows "{word}"' for word in ("undefined", "NaN", "null") if word in report["text"])
            trouble.update(await other_widths(tabs[0]))
            if round % TOWN_SKIP:
                continue
            async with http.post(f"http://localhost:{port}/skip?hours={TOWN_HOURS}") as reply:
                if reply.status != 200:
                    trouble.add("could not skip ahead")
        if page == "dungeon":
            trouble.update(f"nobody saw the dungeon's {phase}" for phase in ("path", "fight", "over") if phase not in seen)
            pictures.extend(seen.values())
        if page == "shop":
            # Random use should get somewhere, or the checks above saw nothing.
            await tabs[0].run("location.hash = '#journal'; await new Promise((done) => setTimeout(done, 800))")
            lines = await tabs[0].run("return document.querySelector('.bob-log').innerText")
            trouble.update(f'the journal never says "{word}"' for word in (" landed a ", "The shop sold ") if word not in lines)
            await tabs[0].run("location.hash = '#shop'; await new Promise((done) => setTimeout(done, 300))")
        if page == "camp":
            await tabs[0].run("location.hash = '#journal'; await new Promise((done) => setTimeout(done, 800))")
            lines = await tabs[0].run("return document.querySelector('.bob-log').innerText")
            trouble.update(f'the journal never says "{word}"' for word in ("camper came back", "is built") if word not in lines)
            await tabs[0].run("location.hash = '#camp'; await new Promise((done) => setTimeout(done, 300))")
        await tabs[0].run("document.querySelector('#ask').close(); document.querySelector('.bob-away button')?.click()")
        # Behind another tab, a page that moves takes seconds to draw a picture of.
        await tabs[0].call("Page.bringToFront")
        # Each part of the page by day or night, whichever it is, then in Night Mode.
        parts = ["#shop", "#shop/counter", "#shop/book"] if page == "shop" else [f"#{page}"] * (2 if page in ("camp", "dungeon") else 1)
        for night in (False, True):
            for number, part in enumerate(parts):
                await tabs[0].run(f"document.body.classList.toggle('night-mode', {str(night).lower()}); location.hash = '{part}'; await new Promise((done) => setTimeout(done, 300)); document.querySelector('main').scrollTop = {0 if number == 0 else 500}")
                pictures.append(await tabs[0].picture())
        if page != "journal":
            help_box = await tabs[0].run(HELP)
            if help_box["words"] < 200:
                trouble.add("the help is missing or very short")
            if help_box["wide"]:
                trouble.add("the help scrolls sideways")
    except (RuntimeError, TypeError, aiohttp.ClientError) as error:
        trouble.add(str(error))
    finally:
        for tab in tabs:
            trouble.update(tab.errors)
            await tab.close()
        sim.terminate()
        await sim.wait()
    return trouble, pictures, pressed


async def play(http, browser, game, bot, folder):
    """Plays one game to the end. Returns what went wrong, and pictures."""
    sim, port = await start_sim(http, folder / f"{game}-{bot}", SPEED)
    tabs, trouble, pictures, pressed = [], set(), [], 0
    try:
        for number, name in enumerate(["Ann"] if bot else ["Ann", "Bobby"], 1):
            tab = await Tab().open(http, browser, f"http://localhost:{port}/?player={number}")
            tabs.append(tab)
            await tab.run(f"const NAME = '{name}', GAME = '{game}', BOT = {str(bot).lower()};{SIT}")
        # Games for more than two wait for someone to press Start.
        await tabs[0].run("await new Promise((done) => setTimeout(done, 200)); [...document.querySelectorAll('.table > .buttons button')].find((b) => b.textContent === 'Start')?.click()")

        looks = [40, 15, 3]  # presses after which to take pictures; the latest are kept
        begun = time.monotonic()
        over = swapped = False
        while not over:
            played = time.monotonic() - begun
            if played > TIME_LIMIT:
                trouble.add(f"not over after {TIME_LIMIT} s and {pressed} presses: {report['status']}")
                break
            if not bot and not swapped and played > LEAVE_AFTER:
                swapped = True
                await tabs[0].run(SWAP_FIRST)
                await tabs[1].run(SWAP_SECOND)
            settings = f"const PRESSES = {5 if bot and looks else 1000};"
            for report in await asyncio.gather(*(tab.run(settings + PLAY) for tab in tabs)):
                pressed += report["pressed"]
                trouble.update(report["trouble"])
                over = over or report["over"]
            if any(tab.errors for tab in tabs):
                break
            if bot and looks and pressed >= looks[-1] and not (over and pictures):
                while looks and pressed >= looks[-1]:
                    looks.pop()
                pictures = await three_themes(tabs[0])
                trouble.update(await other_widths(tabs[0]))
        if bot:
            trouble.update(page_trouble(game) | await other_widths(tabs[0]))
            pictures.append(await tabs[0].picture())
            help_box = await tabs[0].run(HELP)
            if help_box["words"] < 200:
                trouble.add("the help is missing or very short")
            if help_box["wide"]:
                trouble.add("the help scrolls sideways")
            pictures.append(await tabs[0].picture())
        if over:
            await tabs[0].run(CLEAR)
            await asyncio.gather(*(tab.run(CLEARED) for tab in tabs))
    except (RuntimeError, TypeError, aiohttp.ClientError) as error:
        trouble.add(str(error))
    finally:
        for tab in tabs:
            trouble.update(tab.errors)
            await tab.close()
        sim.terminate()
        await sim.wait()
    return trouble, pictures, pressed


async def save_sheet(http, browser, game, pictures):
    """All of a game's pictures in a row, as one file."""
    tab = await Tab().open(http, browser, "about:blank", (WIDTH + 10) * len(pictures), HEIGHT)
    images = "".join(f'<img src="data:image/png;base64,{data}">' for data in pictures)
    frame = (await tab.call("Page.getFrameTree"))["frameTree"]["frame"]["id"]
    await tab.call("Page.setDocumentContent", frameId=frame, html=f'<body style="margin:0;display:flex;gap:10px;background:#888">{images}')
    await tab.run("await Promise.all([...document.images].map((image) => image.decode()))")
    (OUT / f"{game}.png").write_bytes(base64.b64decode(await tab.picture()))
    await tab.close()


async def main():
    catalog = (ROOT / "web" / "games" / "catalog.js").read_text(encoding="utf-8")
    known = re.findall(r"import \* as (\w+)", catalog) + TOWN
    games = sys.argv[1:] or known
    if unknown := set(games) - set(known):
        sys.exit(f"No such game: {', '.join(sorted(unknown))}. There are: {', '.join(known)}")
    if not (exe := find_browser()):
        sys.exit("Chrome or Edge is needed, and neither was found.")
    build = await asyncio.create_subprocess_exec(sys.executable, "-m", "platformio", "run", "-e", "sim", "-s", cwd=ROOT)
    if await build.wait():
        sys.exit("The core did not build.")
    OUT.mkdir(parents=True, exist_ok=True)

    turn = asyncio.Semaphore(AT_ONCE)
    failed = False
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder:
        folder = Path(folder)
        port = free_port()
        browser = f"http://127.0.0.1:{port}"
        # Without the "disable" flags, tabs that aren't in front run slowly.
        chrome = await asyncio.create_subprocess_exec(
            exe, "--headless=new", f"--remote-debugging-port={port}", f"--user-data-dir={folder / 'browser'}",
            "--no-first-run", "--hide-scrollbars", "--disable-background-timer-throttling",
            "--disable-renderer-backgrounding", "--disable-backgrounding-occluded-windows", "about:blank",
            stdout=asyncio.subprocess.DEVNULL, stderr=asyncio.subprocess.DEVNULL)
        try:
            async with aiohttp.ClientSession() as http:
                for _ in range(200):
                    try:
                        async with http.get(f"{browser}/json/version"):
                            break
                    except aiohttp.ClientError:
                        await asyncio.sleep(0.05)

                async def one(game, bot):
                    nonlocal failed
                    async with turn:
                        start = time.monotonic()
                        if game in TOWN:
                            trouble, pictures, pressed = await visit(http, browser, game, folder)
                        else:
                            trouble, pictures, pressed = await play(http, browser, game, bot, folder)
                        if pictures:
                            await save_sheet(http, browser, game, pictures)
                    failed = failed or bool(trouble)
                    kind = "against a bot" if bot else "in two tabs"
                    print(f"{'FAILED' if trouble else 'ok':7}{game} {kind}: {pressed} presses, {time.monotonic() - start:.0f} s", flush=True)
                    for line in sorted(trouble):
                        print(f"       - {line}", flush=True)

                await asyncio.gather(*(one(game, bot) for game in games for bot in ((False,) if game in TOWN else (True, False))))
        finally:
            chrome.terminate()
            await chrome.wait()
    print(f"Pictures are in {OUT.relative_to(ROOT)}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    asyncio.run(main())
