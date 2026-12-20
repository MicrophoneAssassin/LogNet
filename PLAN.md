# LogNet project plan

An offline arcade and camp utility hub for 2 to 4 players. An ESP32-S3 in a 3D-printed case runs a Wi-Fi network and the games; phones and handhelds connect with a browser. No internet or cell service is needed.

Status: phases 1 to 3 finished 2026-12-20. Next: phase 4. See README.md for how to run it.

This file replaces the original Gemini brief. Where they differ, follow this file.

## Hardware

- 3x Hosyond ESP32-S3 N16R8 (16 MB flash, 8 MB octal PSRAM), expected around Christmas 2026. Use one for development, one for camp, one as a flashed spare.
- Ports: `COM` (UART) for flashing and serial, `USB` (native). Either can take power.
- Onboard WS2812 LED on GPIO 48, on some boards GPIO 38. Pin is one constant. **Off at boot.**
- GPIO 35, 36 and 37 belong to the octal PSRAM. Don't use them.
- Clients: iPhone and Android phones, Anbernic RG405M (Android), Anbernic RG40XXH (MuOS).
- Power: Anker PowerCore Essential 20000 (Amazon B07S829LBX) to start. See "Power".
- No deadline. The first trip is a while off.

## Decisions

| Topic | Decision | Why |
|---|---|---|
| Build order | PC simulator first, hardware later | Games can be played and tested in browser tabs without a board |
| Game logic | Plain C++ with no Arduino code | The same rules run in tests, the simulator and the firmware |
| Authority | Server holds all state; clients get only their own view | Keeps hidden cards hidden |
| Main address | `http://192.168.4.1`; `lognet.local` redirects to it | `.local` can be unreliable, and browser storage is separate per address |
| Captive portal | Small page saying "open LogNet in your browser" | The sign-in popup is a limited browser and can close on app switch |
| Service worker | None | Needs HTTPS or loopback. Use HTTP caching with versioned asset URLs |
| Home screen | Manifest, icon and Apple meta tags; full-screen button on Android | Gets most of the PWA feel over plain HTTP |
| Saving | Snapshot to LittleFS after each move or hand | PSRAM is lost when power drops |
| Wi-Fi | SSID `LogNet`, WPA2 password, 8 clients allowed | Keeps neighbors off; the usual default of 4 clients is too tight. A full 4-seat table plus spectators needs the headroom; test the real limit in phase 4 |
| Updates | Two app slots, so firmware can be updated over Wi-Fi | No cable needed once it's in the case |

Browser features that also need a secure page, so don't rely on them: screen wake lock, `crypto.randomUUID`, the modern clipboard API. Phones will sleep during the other player's turn, so reconnecting has to be excellent.

## Architecture

```
core/        Plain C++: rooms, players, notes, settings, message routing, games
  games/     tictactoe, forty_fives; each implements the game interface
firmware/    ESP32 shell: Wi-Fi, portal DNS, mDNS, web server, LED, storage
sim/         PC shell: the same core, plus a small Python web/WebSocket host
web/         Static files served by both shells
  games/     One folder per game
test/        Native unit tests for core
tools/       Asset compression and build helpers
platformio.ini, partitions.csv
```

Folder names may shift to suit PlatformIO. The rule that matters is that `core/` never includes Arduino headers.

**Simulator:** the core compiles to a PC program that exchanges one JSON message per line over stdin/stdout. A Python script serves `web/` and bridges WebSockets to it.

**Game interface:** player range, start (given the seat count), legal moves, apply move, view for a given player, save, restore. Clock and random numbers are passed in so tests are repeatable. The firmware uses the ESP32 hardware random generator for shuffling.

**Rooms:** one table per game with 2 to 4 seats. Each game declares its own `minPlayers`/`maxPlayers` (Tic-Tac-Toe 2 to 2, 45s 2 to 2 for now), and the room's seat count is chosen within that range when the table is created. Seats are numbered from 0. Spectators don't count against the limit; they see public information only. Config has a "free this seat" action for a lost or replaced phone. Whether several tables can run at once is still open (see below).

**Identity:** a player picks a name once. The phone keeps a random token in local storage and sends it on every connect.

**Protocol:** JSON over `/ws`. Clients send small actions; the server replies with the full view for that player plus a version number. Actions carry the version they were based on, so duplicate or stale taps are rejected. Sending full views makes reconnecting the same as a normal update. Clients reconnect automatically and whenever the page becomes visible.

**Time:** the board has no clock. It takes the time from the first phone that connects.

## Toolchain

Checked 2026-12-20. Pin exact versions; don't track "latest" or "stable".

- pioarduino platform `55.03.313` (Arduino core 3.3.13). Core 4.0.0 is newer, but the web server libraries only state support for 2.x and 3.x.
- `ESP32Async/ESPAsyncWebServer` 3.12.1 and `ESP32Async/AsyncTCP` 3.6.1. Their docs don't name the S3 specifically, so prove this early in phase 4.
- PlatformIO in a project virtual environment made with `uv`. pioarduino lists Python 3.15, which is installed.
- PC compiler for tests and the simulator: WinLibs GCC 16.2.0, installed with winget. PC builds use PlatformIO's `native` platform 1.2.1 and ArduinoJson 7.4.3.

Board settings that matter:

```ini
board_build.arduino.memory_type = qio_opi
board_build.flash_mode = qio
board_upload.flash_size = 16MB
board_build.filesystem = littlefs
board_build.partitions = partitions.csv
build_flags = -DBOARD_HAS_PSRAM
```

Partitions: two 3 MB app slots, and most of the remaining ~10 MB as LittleFS. Saved games and notes must survive a web file update, so keep them in a separate small partition.

WebSocket care: call `cleanupClients()` about once a second, close a client whose queue is full instead of discarding messages (it reconnects and gets everything afresh), and handle game messages on one task.

The Wi-Fi password lives in a file that Git ignores, with an example file committed.

## 45s rules

These rules are for exactly two players. A 3-4 player version (partnerships or solo, robbing, first lead, scoring target) is undecided and listed under Later.

House rules confirmed by Casey are marked **(confirmed)**. No authoritative source was found for this exact two-player version. Ranking, robbing and reneging were compared with pagat.com's closely related Twenty-Five.

**Deal:** 52 cards, 5 each (3 then 2). Turn up the next card; its suit is trump. First dealer is random, then the deal alternates. The non-dealer leads the first trick **(confirmed)**; after that, the trick winner leads.

**Ranking, high to low.** A♥ is always the third-highest trump.

| Suit | As trump | Not trump |
|---|---|---|
| ♠ ♣ | 5 J A♥ A K Q 2 3 4 6 7 8 9 10 | K Q J A 2 3 4 5 6 7 8 9 10 |
| ♦ | 5 J A♥ A♦ K Q 10 9 8 7 6 4 3 2 | K Q J 10 9 8 7 6 5 4 3 2 A♦ |
| ♥ | 5 J A♥ K Q 10 9 8 7 6 4 3 2 | K Q J 10 9 8 7 6 5 4 3 2 |

**Robbing:** before the first trick, whoever holds the ace of trumps may swap any other card for the turned-up card. This includes the dealer **(confirmed)**. If the turned-up card is itself the ace, the dealer may take it in exchange for any card. Robbing is optional. When hearts are trump, A♥ is the ace of trumps.

Both players tap "Ready" on every hand, and only an eligible player also sees Rob / Keep. That way the prompt never reveals who holds the ace. Robbing itself is done in the open: the other player sees that the turned-up card was taken, but not which card was given up.

**Playing to a trick**

- Non-trump led: follow suit or play a trump. If you can't follow suit, play anything.
- Trump led (A♥ always counts as a trump): play a trump if you have one, with one exception. A 5 of trumps, J of trumps or A♥ that outranks the **led** card may be held back.
- So if every trump you hold may be held back, any card is legal. Otherwise you must play a trump, and any trump will do.
- The highest trump wins, or the highest card of the led suit if no trump was played.

**Scoring:** 5 points per trick, plus 5 to the player who won the trick with the highest trump played that hand. If no trump was played there is no bonus, so a hand is worth 30 points, or 25 without one.

**Winning:** scores are checked only after the full hand **(confirmed)**. The higher score at 45 or more wins. If tied at 45 or more, play another hand **(confirmed)**, and repeat until the tie breaks.

**Required tests:** every ranking table; robbing by each player, with the ace turned up, and with hearts as trump; holding back against lower and higher led trumps; A♥ led when hearts aren't trump; hands with no trump; 15-15 splits and ties; no hidden card in any opponent or spectator view; save and restore at every step; thousands of random full matches without an illegal state.

**Interface:** large sharp-cornered cards in text/SVG, a clear trump banner, a `[TRUMP]` tag on trump cards including A♥, illegal cards greyed out, and a summary after each hand, which stays until the next dealer deals.

## Hub and style

Bottom taskbar: `Arcade`, `Notes`, `Ref`, `Config`.

- **Arcade:** game list, who's connected, and the netplay card.
- **Notes:** shared scratchpad and messages, with a confirmed clear. Capped in size, saved to flash, and always shown as plain text so a note can't inject code.
- **Ref:** editable HTML file with camp cheat sheets. Starts with placeholders for pie iron recipes, cook times, knots and a packing checklist.
- **Config:** name, Night Mode, LED, TX power, free a seat, connected clients, save status. The LED setting is not saved, so it is always off at boot.
- **Netplay card:** host address, client count, and RetroArch steps for NES and SNES. Both devices should use the same core, version and ROM. Notes: netplay is not link-cable emulation; same-game GB/GBC works through TGB Dual or SameBoy, and gpSP emulates the GBA wireless adapter. The host's address is the hosting handheld's, not `192.168.4.1`.

Retro-modern 90s look: no external fonts or images, square corners, 2px bevels that invert when pressed, title bars such as `[LOGNET.EXE]`, `[NOTES.TXT]` and `[45S.EXE]`. Monospace for chrome and scores, `system-ui` at 15-16px for reading. Touch targets at least 44px, `100dvh`, no sideways scrolling. Suits must be distinguishable by shape, since Night Mode removes color differences.

```css
:root {
  --bg: #120e0a; --surface: #211912;
  --border-hi: #4a3828; --border-lo: #090604;
  --text: #ffe4b5; --accent: #ffb000;
}
body.night-mode {
  --bg: #000000; --surface: #140404;
  --border-hi: #4a0e0e; --border-lo: #000000;
  --text: #ff3b3b; --accent: #ff6b6b;
}
```

Night Mode is saved per phone. Screen brightness matters more than color for night vision, so suggest turning it down too.

## Power

Two unknowns need measuring: how much the board draws, and whether the Anker stays on at that draw.

- Rough estimate, not measured: 0.5-0.7 W, which would give the 20,000 mAh bank around 3-5 days.
- Test the Anker before buying anything. Run it overnight with no phones connected, which is the worst case.
- If it shuts off, try its low-current mode if it has one, then a small USB keep-alive load, then a bank with a true "always on" mode (Voltaic is the lead, not yet verified).
- TX power has Low / Medium / High. Treat it as a range setting until measurements show it saves power. Lower draw can also make shutoff more likely.
- A cheap inline USB power meter is the one useful purchase. Get one that passes low currents accurately.

## Phases

**1. Foundation (done).** Git repo, toolchain, core, rooms, simulator, Tic-Tac-Toe with a plain page.
Done when: tests pass, and two browser tabs finish a game, including a refresh mid-game and a simulator restart mid-game.

**2. Hub (done).** Theme, Night Mode, Arcade, Notes, Ref, Config, reconnect handling.
Done when: every screen works at phone size, two tabs share notes live, and settings persist.

**3. 45s (done).** Rules and tests first, then the table.
Done when: all the tests above pass, and a full match plays through in two tabs.

**4. Hardware.** Start with a bare test: boot, PSRAM, LED pin, Wi-Fi, WebSocket. Then port the shell, portal, storage and wireless updates. Write flashing notes: `COM` port, upload firmware, then upload the filesystem image.
Done when: an iPhone and an Android phone finish a 45s match, and it resumes after the plug is pulled.

**5. Camp readiness.** Overnight power test, range, handheld netplay, case fit and heat, spare board flashed.
Done when: it runs a full night unattended and both handhelds complete a netplay session.

**Seat generalization (new, before phase 4).** Rework the core from fixed seats 0 and 1 to a seat count of 2 to 4: game interface, rooms, protocol, simulator, and the Tic-Tac-Toe and 45s code and tests. Behaviour of both games must not change.
Done when: all existing tests pass unchanged in meaning, rooms can be created with 2 to 4 seats in tests, and the two games still play through in two tabs.

**Later:** Battleship, other games, a 3-4 player 45s variant once its rules are decided, a 3-4 player game to use the larger tables, turn indicator on the LED.

## Still open

The boards and the Wi-Fi password are needed for phase 4.

- Can several tables run at once, or one table per game? Currently one.
- 3-4 player 45s rules: partnerships or solo, robbing, first lead, scoring target.
- Wi-Fi password: Casey picks one before phase 4.
- Which board LED pin is correct: check in phase 4.
- Case design: needs the board measured in hand. Leave access to the ports and reset button, and don't cover the antenna end with metal.
- Real Ref content: Casey can edit `web/ref.html` any time.
- RetroArch menu names on the netplay card: check them on the handhelds in phase 5.
