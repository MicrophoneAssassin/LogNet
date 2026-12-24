# LogNet design

Part of the [roadmap](../PLAN.md).

## Decisions

| Topic | Decision | Why |
|---|---|---|
| Build order | PC simulator first, hardware later | Games can be played and tested in browser tabs without a board |
| Game logic | Plain C++ with no Arduino code | The same rules run in tests, the simulator and the firmware |
| Authority | Server holds all state; clients get only their own view | Keeps hidden cards hidden |
| Main address | `http://192.168.4.1`; `lognet.local` redirects to it | `.local` can be unreliable, and browser storage is separate per address |
| Captive portal | Small page saying "open LogNet in your browser". Once an iPhone has shown it, its internet check passes | The sign-in popup is a limited browser and can close on app switch. Without the pass, closing it warns that there is no internet |
| Service worker | None | Needs HTTPS or loopback. Use HTTP caching with versioned asset URLs |
| Home screen | Manifest, icon and Apple meta tags; full-screen button on Android | Gets most of the PWA feel over plain HTTP |
| Saving | Snapshot to LittleFS after each move or hand | PSRAM is lost when power drops |
| Wi-Fi | SSID `LogNet`, WPA2 password, 8 clients allowed | Keeps neighbors off; the usual default of 4 clients is too tight |
| Updates | Two app slots, so firmware can be updated over Wi-Fi | No cable needed once it's in the case |

Browser features that also need a secure page, so don't rely on them: screen wake lock, `crypto.randomUUID`, the modern clipboard API. Phones will sleep during the other player's turn, so reconnecting has to be excellent.

## Architecture

```
core/        Plain C++: rooms, players, notes, settings, message routing, games
  world/     Bobtown: trip clock, weather, journal and what everyone shares
  games/     Rules and a bot for each game, plus shared cards
firmware/    ESP32 shell: Wi-Fi, portal DNS, mDNS, web server, LED, storage
sim/         PC shell: the same core, plus a small Python web/WebSocket host
web/         Static files served by both shells
  games/     One folder per game, plus shared cards, dice and player strips
  world/     Bobtown's pages
test/        Native unit tests for core
tools/       Test runner, page checks and build helpers
platformio.ini, partitions.csv
```

Folder names may shift to suit PlatformIO. The rule that matters is that `core/` never includes Arduino headers.

**Simulator:** the core compiles to a PC program that exchanges one JSON message per line over stdin/stdout. A Python script serves `web/` and bridges WebSockets to it.

**Game interface:** player limits, start, legal moves, apply move, view for a given player, save, restore, and optionally a bot. Clock and random numbers are passed in so tests are repeatable. The firmware uses the ESP32 hardware random generator for shuffling.

**Rooms:** one table per game with 2 to 4 seats, set by the game. Extra devices can watch, seeing public information only. A game starts by itself when every seat is filled. If a game allows fewer players, anyone seated can start it early; players move up to the first seats, and the others stay closed until it ends. Config has a "free this seat" action for a lost or replaced phone, which keeps the game. When the last person leaves, the table clears, bots included.

**Bots:** a seated player can put a bot in an empty seat, even mid-game, and remove it to let a person in. A bot is a plain function that gets only the view and legal moves a person in that seat would be sent, so it can't see hidden cards. The shell calls `Hub::tick()` several times a second, and a bot moves after a pause the game chooses, so people can follow. The Tic-Tac-Toe bot misses forks on purpose, so it can be beaten. The Auction 45s bot bids what its best suit's trumps are worth, keeps trumps and kings in the draw, and takes tricks as cheaply as it can, leaving a trick its partner is winning. It wins nearly every match against random play, mostly because random bidders are set so often.

**Identity:** a player picks a name once. The phone keeps a random token in local storage and sends it on every connect.

**Protocol:** JSON over `/ws`. Clients send small actions; the server replies with the full view for that player plus a version number. Actions carry the version they were based on, so duplicate or stale taps are rejected. When players choose at once, one player's move doesn't make the other's stale, as long as their own choice is still the same. Sending full views makes reconnecting the same as a normal update. Clients reconnect automatically and whenever the page becomes visible. The first reply names the version of the web files, so a page left open during an update reloads itself.

## Hub and style

Bottom taskbar, as on a 90s desktop: a Start button, a button for the window on show, and the phone's own time. A game this player is sitting in gets a button too, marked "Your turn" when it is. From an iPhone's Home Screen, the bar's bottom corners follow the screen's; the radius comes from a list of screen sizes in `web/taskbar.js`, so a new size needs adding there.

The Start menu lists `Arcade`, `Notes`, `Ref`, `Config` and `Task Manager`, then Night Mode and Shut Down. Shut Down only blacks out that phone's screen until the next tap. A folder opens in place, below its own line: [Bobtown](bobtown.md) has one, and the [camp utilities](utilities.md) will. Its pages load when first opened, unlike the games.

- **Arcade:** game list, who's connected, and the netplay card.
- **Notes:** shared checklist and scratchpad. Ticked items stay, with the name of who did them, until someone removes them. A full list refuses new items instead of dropping old ones. Removing and clearing are confirmed. Capped in size, saved to flash, and always shown as plain text so a note can't inject code.
- **Ref:** editable HTML file with camp cheat sheets. Starts with placeholders for pie iron recipes, cook times, knots and a packing checklist.
- **Config:** name, Night Mode, theme, LED, TX power, free a seat, connected clients, save status. The LED setting is not saved, so it is always off at boot.
- **Task Manager:** every game in progress, with a button to end it, and how the board is doing: uptime, memory, storage, chip temperature and why it last restarted. Ending a game is confirmed, empties the table for everyone and can't be undone. Anyone can do it, as with freeing a seat, so an abandoned table never gets stuck. A game's own page can end it too, with "End game" for its players and "Clear table" for anyone once it is over or everybody has gone. The page asks for the readings every few seconds while it is on show. Whatever the machine can't measure says so, which on the simulator is nearly everything.
- **Netplay card:** host address, client count, and RetroArch steps for NES and SNES. Both devices should use the same core, version and ROM. Notes: netplay is not link-cable emulation; same-game GB/GBC works through TGB Dual or SameBoy, and gpSP emulates the GBA wireless adapter. The host's address is the hosting handheld's, not `192.168.4.1`.

Retro-modern 90s look: no external fonts or images, square corners (except the taskbar's on an iPhone), 2px bevels that invert when pressed, title bars such as `[LOGNET.EXE]`, `[NOTES.TXT]` and `[45S.EXE]`. Monospace for chrome and scores, `system-ui` at 15-16px for reading. Touch targets at least 44px, `100dvh`, no sideways scrolling. Suits must be distinguishable by shape, since Night Mode removes color differences.

Every game has its own UI inside the table window, rather than following the theme: Tic-Tac-Toe is sticks and pebbles in the dirt, Four in a Row an upright plastic board, Yacht a ship's log on deck, Farkle a leather dice tray, 45s a plaid blanket and Cribbage a wooden board on felt. [Bobtown](bobtown.md) is a lakeside town. Night Mode still applies to them. They are drawn with CSS and SVG only, at most 32 KB each, so they scale to any phone and stay small on the board. See "The page" in [adding-a-game.md](adding-a-game.md).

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

Those are the default theme, Campfire, and Night Mode. Config also offers Fleece Vest (90s fleece color blocking: teal, purple, magenta, gold), Desktop 95, Paper Cup, Pocket LCD and Ranger. Desktop 95 and Paper Cup are light. The names are in `web/themes.js` and the colors at the top of `web/style.css`; adding a theme means one line in the first and one block in the second. Themes may also set `--page`, `--bar`, `--bar-text` and `--chrome` (behind the windows, title bars, header and taskbar), which otherwise follow the main colors. Text and accent need a contrast of at least 4.5:1 on every background they appear on.

The theme and Night Mode are saved per phone, and Night Mode covers whichever theme is picked. Screen brightness matters more than color for night vision, so suggest turning it down too.
