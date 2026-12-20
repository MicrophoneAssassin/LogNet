# LogNet

![LogNet](docs/banner.svg)

An offline arcade and camp hub for an ESP32-S3. See [PLAN.md](PLAN.md) for the roadmap and [docs/](docs/design.md) for decisions.

So far: the game core, a PC simulator, Tic-Tac-Toe, the hub with Arcade, Notes, Ref and Config, the card game 45s and Four in a Row, each playable against a bot (phases 1 to 3b, and 3c under way). The house rules for 45s are in [docs/45s-rules.md](docs/45s-rules.md).

![LogNet hardware to scale: a quarter, an ESP32-S3-DevKitC-1 board and a 16 inch campfire log](docs/hardware-scale.svg)

## Gallery

Screenshots from the PC simulator, at phone size.

<table>
  <tr>
    <td align="center"><img src="docs/screenshots/arcade.jpg" width="200" alt="Arcade"><br>Arcade</td>
    <td align="center"><img src="docs/screenshots/start-menu.jpg" width="200" alt="Start menu"><br>Start menu</td>
    <td align="center"><img src="docs/screenshots/forty-fives.jpg" width="200" alt="45s"><br>45s</td>
    <td align="center"><img src="docs/screenshots/tictactoe.jpg" width="200" alt="Tic-Tac-Toe"><br>Tic-Tac-Toe</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/notes.jpg" width="200" alt="Notes"><br>Notes</td>
    <td align="center"><img src="docs/screenshots/config.jpg" width="200" alt="Config"><br>Config</td>
    <td align="center"><img src="docs/screenshots/night-mode.jpg" width="200" alt="Night Mode"><br>Night Mode</td>
    <td></td>
  </tr>
</table>

## Play on this PC

```powershell
uv run python sim/host.py
```

Open the two addresses it prints in two browser tabs. `?player=2` gives the second tab its own identity; without it, both tabs are the same player. `Ctrl+C` stops the simulator, and the game carries on when you start it again.

To play alone, sit down and tap "Add bot" on the other seat.

| Option | Effect |
|---|---|
| `--lan` | Lets phones on your Wi-Fi connect, at this PC's address on port 8045 |
| `--port 9000` | Uses another port |
| `--no-build` | Skips rebuilding the core |

Saves are in `.sim-data/`. Delete that folder to start clean.

## Edit the Ref page

Change [web/ref.html](web/ref.html) and reload the page. It starts with placeholders.

## Run the tests

```powershell
uv run pio test -e test
```

## Set up a new PC

1. Install [uv](https://docs.astral.sh/uv/).
2. Install the C++ compiler, then open a new terminal:

```powershell
winget install --id BrechtSanders.WinLibs.POSIX.UCRT --exact --version 16.2.0-14.0.0-r3
```

`uv` and PlatformIO download everything else, at pinned versions, on first use.

## Add a game

1. Implement `core/game.h` in `core/games/`, with a bot if it can have one, and add it to `core/games/catalog.h`.
2. Add its page module in `web/games/<id>/` and list it in `web/games/catalog.js`.
3. Add tests in `test/test_<id>/`. `test/support/bots.h` plays bots against each other.

The messages between browser and server are listed in `core/hub.h`.
