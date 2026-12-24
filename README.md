# LogNet

![LogNet](docs/banner-90s.svg)

An offline arcade and camp hub for an ESP32-S3. See [PLAN.md](PLAN.md) for the roadmap and [docs/](docs/design.md) for decisions.

So far: the game core, a PC simulator, Tic-Tac-Toe, the hub with Arcade, Notes, Ref, Config and Task Manager, the card game Auction 45s for 2 to 4, Cribbage, Four in a Row, Mancala and the dice games Yacht and Farkle, each playable against a bot (phases 1 to 3b, and 3c under way). Each game has its own look, such as a wooden Cribbage board on felt. The house rules for Auction 45s are in [docs/45s-rules.md](docs/45s-rules.md).

[Bobtown](docs/bobtown.md) is three larger games that share one world for a weekend trip. All three are built: a tackle shop, a camp and a dungeon. Four [camp utilities](docs/utilities.md) are designed.

![LogNet hardware to scale: a quarter, an ESP32-S3-DevKitC-1 board and a 16 inch campfire log](docs/hardware-scale.webp)

## Gallery

Screenshots from the PC simulator, at phone size.

<table>
  <tr>
    <td align="center"><img src="docs/screenshots/arcade.jpg" width="200" alt="Arcade"><br>Arcade</td>
    <td align="center"><img src="docs/screenshots/start-menu.jpg" width="200" alt="Start menu"><br>Start menu</td>
    <td align="center"><img src="docs/screenshots/task-manager.jpg" width="200" alt="Task Manager"><br>Task Manager</td>
    <td align="center"><img src="docs/screenshots/config.jpg" width="200" alt="Config and themes"><br>Config and themes</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/forty-fives.jpg" width="200" alt="Auction 45s"><br>Auction 45s</td>
    <td align="center"><img src="docs/screenshots/cribbage.jpg" width="200" alt="Cribbage"><br>Cribbage</td>
    <td align="center"><img src="docs/screenshots/yacht.jpg" width="200" alt="Yacht"><br>Yacht</td>
    <td align="center"><img src="docs/screenshots/farkle.jpg" width="200" alt="Farkle"><br>Farkle</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/four-in-a-row.jpg" width="200" alt="Four in a Row"><br>Four in a Row</td>
    <td align="center"><img src="docs/screenshots/tictactoe.jpg" width="200" alt="Tic-Tac-Toe"><br>Tic-Tac-Toe</td>
    <td align="center"><img src="docs/screenshots/notes.jpg" width="200" alt="Notes"><br>Notes</td>
    <td align="center"><img src="docs/screenshots/night-mode.jpg" width="200" alt="Night Mode"><br>Night Mode</td>
  </tr>
</table>

## Play on this PC

```powershell
uv run python sim/host.py
```

The same command works on macOS. Install the Xcode command line tools (`xcode-select --install`) and [uv](https://docs.astral.sh/uv/) first.

Open the two addresses it prints in two browser tabs. `?player=2` gives the second tab its own identity; without it, both tabs are the same player. `Ctrl+C` stops the simulator, and the game carries on when you start it again.

To play alone, sit down and tap "Add bot" on the other seat.

| Option | Effect |
|---|---|
| `--lan` | Lets phones on your Wi-Fi connect, at this PC's address on port 8045 |
| `--port 9000` | Uses another port |
| `--no-build` | Skips rebuilding the core |
| `--data folder` | Keeps the saves in another folder |
| `--phones 20` | Lets more than 8 phones connect, which the board can't |
| `--log` | Writes who joined and what they played to `play-log.jsonl` in the save folder |
| `--speed 20` | Runs time 20 times faster, for testing |

Saves are in `.sim-data/`. Delete that folder to start clean.

## Host a play test

1. Reserve this PC's address in the router, then make a page with a QR code to print. It lands in `.pio/qr/`:

```powershell
uv run tools/qr_sheet.py
```

2. Start LogNet with fresh saves and a log. The log holds the names people type, so tell them. [sim/play_log.py](sim/play_log.py) lists what is in it:

```powershell
uv run python sim/host.py --lan --log --phones 20 --data C:\LogNet-party
```

There is one table per game. For a second one, start another copy with `--port 8046` and its own `--data` folder, and make its page with `--port 8046`.

## Edit the Ref page

Change [web/ref.html](web/ref.html) and reload the page. It starts with placeholders.

## Run the tests

```powershell
uv run python tools/test.py
```

Add a suite's name, such as `cribbage`, to run just that one.

To check the pages too, this plays every game to the end in a hidden Chrome or Edge, and saves pictures of each in `.pio/try/`. It also takes names, such as `yacht`.

```powershell
uv run python tools/try_games.py
```

## Build for the board

```powershell
uvx --python 3.12 --from platformio==6.2.0 pio run -e board
```

[docs/hardware.md](docs/hardware.md) has the steps to flash it, under "Flash the hub".

## Set up a new PC

1. Install [uv](https://docs.astral.sh/uv/).
2. Install the C++ compiler, then open a new terminal:

```powershell
winget install --id BrechtSanders.WinLibs.POSIX.UCRT --exact --version 16.2.0-14.0.0-r3
```

`uv` and PlatformIO download everything else, at pinned versions, on first use.

## Add a game

Follow [docs/adding-a-game.md](docs/adding-a-game.md): rules and a bot in `core/games/`, tests in `test/`, a page module in `web/games/`. The next games are queued in [PLAN.md](PLAN.md), phase 3c.

The messages between browser and server are listed in `core/hub.h`.
