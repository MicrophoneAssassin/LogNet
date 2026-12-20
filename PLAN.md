# LogNet roadmap

An offline arcade and camp utility hub, built mainly for two players. Tables of 3 to 4 are planned for later. An ESP32-S3 in a 3D-printed case runs a Wi-Fi network and the games; phones connect with a browser, and handhelds join the Wi-Fi for emulator netplay. No internet or cell service is needed.

Status: phases 1 to 3 finished 2026-12-20. Next: phase 4 once the boards arrive. Phases 3b and 3c can go first. See [README.md](README.md) for how to run it.

This file replaces the original Gemini brief. Where they differ, follow these files.

## Docs

- [docs/design.md](docs/design.md): decisions, architecture, protocol, hub screens and style.
- [docs/45s-rules.md](docs/45s-rules.md): the 45s house rules, required tests and interface.
- [docs/hardware.md](docs/hardware.md): boards, pins, toolchain, board settings, power.

## Phases

- [x] **1. Foundation.** Git repo, toolchain, core, rooms, simulator, Tic-Tac-Toe with a plain page.
  Done when: tests pass, and two browser tabs finish a game, including a refresh mid-game and a simulator restart mid-game.
- [x] **2. Hub.** Theme, Night Mode, Arcade, Notes, Ref, Config, reconnect handling.
  Done when: every screen works at phone size, two tabs share notes live, and settings persist.
- [x] **3. 45s.** Rules and tests first, then the table.
  Done when: all the required tests pass, and a full match plays through in two tabs.
- [ ] **3b. Seats and bots (optional).** Do this while waiting for the boards, and stop at a clean point if they arrive first. Rework the core from fixed seats 0 and 1 to 2 to 4 seats, where each seat is a human or a bot. Details are under "Later".
  Done when: both existing games play as before, a bot can fill a seat in each, and bot-vs-bot games run in the native tests.
- [ ] **3c. More games (optional).** Build games from [docs/games.md](docs/games.md), in its ranked order, each with a bot. Pause at a clean point when the boards arrive.
  Done when: each game plays through in the simulator against a bot and in two tabs, and its tests pass.
- [ ] **4. Hardware.** Start with a bare test: boot, PSRAM, LED pin, Wi-Fi, WebSocket. Then port the shell, portal, storage and wireless updates. Write flashing notes: `COM` port, upload firmware, then upload the filesystem image.
  Done when: an iPhone and an Android phone finish a 45s match, and it resumes after the plug is pulled.
- [ ] **5. Camp readiness.** Overnight power test, range, handheld netplay, case fit and heat, spare board flashed.
  Done when: it runs a full night unattended and both handhelds complete a netplay session.

## Later

- Other games, ranked in [docs/games.md](docs/games.md), and a turn indicator on the LED.
- Bot (computer) seats, so 1-2 humans can share a table with 1-3 computer players, both versus and co-op. Do this with the 3-4 seat rework, so a seat is either human or bot, and the bot gets the same view and legal moves a human does.
- 3-4 player tables (phase 3b). This means reworking the core from fixed seats 0 and 1 to a seat count of 2 to 4 (game interface with `minPlayers`/`maxPlayers`, rooms, protocol, simulator, and both games and their tests), with no change to how the two-player games play. Spectators would sit outside the seat limit. Check the 8-client Wi-Fi limit against a full table plus spectators.
- A 3-4 player 45s variant, once its rules are decided: partnerships or solo, robbing, first lead, scoring target. The current rules are two-player only.
- Whether several tables can run at once. Currently one table per game.

## Still open

The boards and the Wi-Fi password are needed for phase 4.

- [ ] Wi-Fi password: Casey picks one before phase 4.
- [ ] Which board LED pin is correct: check in phase 4.
- [ ] Case design: needs the board measured in hand. Leave access to the ports and reset button, and don't cover the antenna end with metal.
- [ ] Real Ref content: Casey can edit `web/ref.html` any time.
- [ ] RetroArch menu names on the netplay card: check them on the handhelds in phase 5.
