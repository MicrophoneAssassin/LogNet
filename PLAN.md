# LogNet roadmap

An offline arcade and camp utility hub, built mainly for two players. Tables seat up to 4, and bots can fill empty seats. Auction 45s, Yacht and Farkle play 2 to 4; the other games so far are for two. An ESP32-S3 in a 3D-printed case runs a Wi-Fi network and the games; phones connect with a browser, and handhelds join the Wi-Fi for emulator netplay. No internet or cell service is needed.

Handhelds only matter for the RetroArch netplay guide. The hub and its games are for phones, so they don't need handheld layouts or testing.

Status: phases 1 to 3b finished 2026-12-20. Phase 3c under way: Four in a Row, Yacht, Farkle, Cribbage and Mancala are done, Nine Men's Morris is next in the queue below. All seven games have had their own UI since 2026-12-21, and new ones need one too. Phase 4 has started: the first board passed its bare hardware test on 2026-12-22, and the hub was ported and boots on it the same day. It worked from a first phone on 2026-12-23. Trying the other kind of phone and playing a full match are next. Bobtown is under way: the shared world, the tackle shop, the camp, the dungeon, and arcade tokens and visitors are built. The shop still needs playing to see if landing a fish stays fun. Four camp utilities are designed but not scheduled; see "Later". See [README.md](README.md) for how to run it.

This file replaces the original Gemini brief. Where they differ, follow these files.

## Docs

- [docs/design.md](docs/design.md): decisions, architecture, protocol, hub screens and style.
- [docs/45s-rules.md](docs/45s-rules.md): the Auction 45s house rules, required tests and interface.
- [docs/hardware.md](docs/hardware.md): boards, pins, toolchain, board settings, power.
- [docs/bobtown.md](docs/bobtown.md): Bobtown, three larger games sharing one world for a weekend trip. All three are built.
- [docs/utilities.md](docs/utilities.md): four camp utilities. Designed, not scheduled.
- [docs/handhelds.md](docs/handhelds.md): candidate NES, SNES and GBA games for handheld netplay.

## Phases

- [x] **1. Foundation.** Git repo, toolchain, core, rooms, simulator, Tic-Tac-Toe with a plain page.
  Done when: tests pass, and two browser tabs finish a game, including a refresh mid-game and a simulator restart mid-game.
- [x] **2. Hub.** Theme, Night Mode, Arcade, Notes, Ref, Config, reconnect handling.
  Done when: every screen works at phone size, two tabs share notes live, and settings persist.
- [x] **3. 45s.** Rules and tests first, then the table.
  Done when: all the required tests pass, and a full match plays through in two tabs.
- [x] **3b. Seats and bots (optional).** Tables of 2 to 4 seats, where each seat is a human or a bot. See "Rooms" and "Bots" in [docs/design.md](docs/design.md).
  Done when: both existing games play as before, a bot can fill a seat in each, and bot-vs-bot games run in the native tests.
- [ ] **3c. More games (optional).** Build games from [docs/games.md](docs/games.md), each with a bot, following [docs/adding-a-game.md](docs/adding-a-game.md). Pause at a clean point when the boards arrive.
  Done when: each game plays through in the simulator against a bot and in two tabs, its tests pass, and its HELP box has the full rules.

  The simpler games go first, one per chat on Sonnet, in this order. Tick each one off here when it's committed. In both lists, the engine games come first: they build shared code that later games reuse. See "Engine games" in [docs/games.md](docs/games.md).
  - [x] Four in a Row
  - [x] Yacht: the first dice game and the first real table of 3-4. Builds `web/games/dice.js`.
  - [x] Farkle: reuses the dice (`web/games/dice.js`).
  - [x] Mancala (Kalah): engine game. Makes the search bot from Four in a Row shared, and allows extra turns.
  - [ ] Nine Men's Morris: engine game, on the shared search. A mill removes a piece, so a turn can need two choices.
  - [ ] Crazy Eights: engine game. Builds the draw and discard piles, for 2 to 4 hands.
  - [ ] Hex: the bot needs a shortest-path measure, since plain search is weak on Hex.
  - [ ] Shut the Box: two seats; alone means against a bot.
  - [ ] Mastermind / Bulls and Cows: the code stays hidden from the breaker.
  - [ ] Dots and Boxes: completing a box earns another turn.

  Saved for Opus, since their rules or bots are harder to get right:
  - [x] Cribbage: two seats. Moves the 45s cards to `web/games/cards.js` and `core/games/cards.h` for later card games.
  - [ ] Liar's Dice: engine game. Builds claims and challenges, on the existing dice.
  - [ ] Gin Rummy: engine game, on the Crazy Eights piles. Adds finding sets and runs.
  - [ ] Love Letter-style: engine game. Adds secret roles and choosing a target.
  - [ ] Oh Hell: engine game. Builds shared trick-taking, with bids and changing trumps.
  - [ ] Euchre: engine game, on the shared tricks. Adds partners and a reordered trump suit.
  - [ ] Hanabi-style and the rest of the trick-taking games.
- [ ] **4. Hardware.** Start with a bare test: boot, PSRAM, LED pin, Wi-Fi, WebSocket. The first board passed on 2026-12-22; see "Bare hardware test" in [docs/hardware.md](docs/hardware.md). The shell, portal and storage are ported, and the flashing steps are under "Flash the hub" there. The hub worked from a first phone on 2026-12-23. Still to do: try it on the other kind of phone, check the portal page on both, and wireless updates.
  Done when: an iPhone and an Android phone finish an Auction 45s match, and it resumes after the plug is pulled.
- [ ] **5. Camp readiness.** Overnight power test, range, handheld netplay, case fit and heat, spare board flashed.
  Done when: it runs a full night unattended and both handhelds complete a netplay session.

## Later

- Bobtown: a tackle shop, a camp and a dungeon that share one world. Design and build order in [docs/bobtown.md](docs/bobtown.md). The shared world, shop, camp, dungeon, arcade tokens and visitors are done. Still owed is a stop to play them: is landing a fish fun ten times in a row? Next is step 6, the later additions. Paint and signs to buy are in the design but not built.
- Camp utilities: a campfire deck, sun and moon times, a star guide and a knot trainer. Design in [docs/utilities.md](docs/utilities.md).
- Weather sensor (optional): a page showing temperature, humidity and air pressure, with a pressure graph. Two BME280 modules (GY-BME280) are bought. Wire one by I2C: VCC to 3V3 (not 5V), GND, SCL to GPIO 9, SDA to GPIO 8. Check that its ID register reads `0x60`, since `0x58` is a BMP280 with no humidity. Mount it outside the case, away from the board's heat and the sun.
- Other games, listed in [docs/games.md](docs/games.md), and a turn indicator on the LED.
- Check the 8-client Wi-Fi limit against a full table of 4 plus spectators.
- Whether several tables can run at once. Currently one table per game.

## Still open

The boards and the Wi-Fi password are needed for phase 4.

- [ ] Wi-Fi password: Casey picks one before phase 4.
- [x] Which board LED pin is correct: GPIO 48, checked on the first board.
- [ ] Case design: needs the board measured in hand. Leave access to the ports and reset button, and don't cover the antenna end with metal.
- [ ] Bobtown: how many people usually play, and who Bob is. See "Still open" in [docs/bobtown.md](docs/bobtown.md).
- [ ] Real Ref content: Casey can edit `web/ref.html` any time.
- [ ] RetroArch menu names on the netplay card: check them on the handhelds in phase 5.
- [ ] GBA link play through gpSP: the wireless adapter works, but only with games that support it. Find out which. See [docs/handhelds.md](docs/handhelds.md).
