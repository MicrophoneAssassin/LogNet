# Adding a game

Part of the [roadmap](../PLAN.md). The checklist for one game from [games.md](games.md), start to commit, written so a fresh chat can follow it without the history. Copy the closest existing game rather than starting blank:

| Copy from | When the new game has |
|---|---|
| Four in a Row (`four_in_a_row`) | A board, open information, a search bot |
| 45s (`forty_fives`) | Cards, hidden hands, several phases, a heuristic bot |
| Cribbage (`cribbage`) | Cards, and both players choosing at once |
| Tic-Tac-Toe (`tictactoe`) | Nothing more than a tiny board |

If the game is under "Engine games" in [games.md](games.md), it also builds code that later games reuse; that section says what. Put the shared part in its own files next to `cards.h` in `core/games/` or `cards.js` in `web/games/`, and keep the game's own rules out of it. If it takes code from a finished game, move that game onto the shared version in the same commit, with its tests still passing. For any other game, check that section for shared code to reuse.

## 1. Rules in the core

`core/games/<id>.h` and `.cpp`, implementing `Game` from [core/game.h](../core/game.h).

- **id:** short snake_case, such as `yacht` or `nine_mens_morris`. The table is saved as `room_<id>`, so keep it short and never rename it after release.
- **Seats:** override `minPlayers()` and `maxPlayers()` for 2 to 4. One person plays alone by adding bots; one-seat tables are not supported. If the player count can vary, `save()` must include it.
- **Moves** are small JSON values: a number, or a short string or object. If players choose at once, see the comment on `legalMoves` in `game.h`. `apply()` returns false and changes nothing for anything illegal, including the wrong type.
- **Randomness** comes only from `ctx.next()`: dice, shuffles, deals. Never `rand()` or a clock, or the tests stop being repeatable.
- **Hidden information** stays out of `view()` for anyone who shouldn't see it: other hands, a secret code, the deck. `save()` writes everything, secrets included.
- **restore()** checks the data really describes a reachable state and returns false otherwise. Look at `FourInARow::restore` for the kind of checks.
- **Register it** at the end of `addAllGames()` in [core/games/catalog.h](../core/games/catalog.h). Adding at the end keeps the Arcade order and `kTicTacToe` in the hub tests stable.

## 2. The bot

A plain function given only that seat's view and the legal moves; see the comment on `Bot` in `game.h`.

- It must be **beatable** by a person who pays attention, and should still beat random play nearly always.
- Choose between equally good moves with `ctx.next()`, so games vary.
- Keep each move to a few milliseconds on a PC. The ESP32 is far slower and runs bots inside `Hub::tick()`. Four in a Row's 4-deep alpha-beta search is a sensible ceiling.
- Override `botPauseMs()` only if the default second feels wrong, such as a dice roll people want to see.

## 3. Tests

`test/test_<id>/test_main.cpp`. Start from [test/test_four_in_a_row/test_main.cpp](../test/test_four_in_a_row/test_main.cpp), whose helpers (`play`, `legal`, `view`, `saved`, `restore`) carry over. Cover at least:

- Who starts, and that only the player to move has legal moves.
- Bad moves rejected with the saved state unchanged.
- Every way the game ends: each kind of win, draws, scoring edge cases.
- `restore()` rejecting nonsense, and an older save shape if one exists.
- 2000 random games, saved and restored before every move.
- Bot cases: takes a win, blocks a loss, plus one rule the game is known for.
- Bot against `randomMove` from [test/support/bots.h](../test/support/bots.h), with a win-rate floor, and bot against bot to the end.

Also add a `playThrough("<id>", steps)` test to [test/test_seats/test_main.cpp](../test/test_seats/test_main.cpp): a person against the bot with a power cut before every step.

While working on it, run only its own suite. Before committing, run them all; they go side by side.

```powershell
uv run python tools/test.py <id>
uv run python tools/test.py
```

All tests must pass with no compiler warnings, which the script counts as failures.

## 4. The page

`web/games/<id>/<id>.js` and `<id>.css`, listed in [web/games/catalog.js](../web/games/catalog.js). The module exports `file`, `seatLabels`, `status(room)`, `render(root, room, connected, play)` and `help`; see the comment at the top of the catalog.

- `file` is an 8.3-style title such as `YACHT.EXE`.
- Build the DOM once, then only update it in `render()`, as Four in a Row does. Link the CSS from the module.
- **Every game has its own UI:** its own layout, colors and materials, like a real thing on the table, whatever the hub's theme. Cribbage's wooden board on felt is the standard to match. New colors on a plain layout aren't enough: give it a playing surface, and seat the players around it.
  - Keep every style inside the game's own class so it doesn't leak into the hub. Set the theme's variables (`--bg`, `--text`, `--accent` and so on) there, and buttons follow.
  - Night Mode must turn everything dark and red, with outlines in place of materials: a `.night-mode .<class>` block that sets every variable again.
  - Tell players and pieces apart by shape or text, never by color alone, and keep text at a contrast of at least 4.5:1. Put words on a plain panel, not on a pattern.
  - `web/games/players.js` draws a strip for each player, with their piece, name and score. `seatAround()` puts one above and one below a two-player board.
- **Keep it small and scalable for the ESP32-S3,** which stores every page and sends it to every phone. Draw with CSS and SVG: no image files, fonts or libraries. One game's folder may take up to 32 KB. Use fractions and `minmax(0, 1fr)` rather than fixed widths, so the page fits from 320 to 560px.
- Touch targets at least 44px at 375px wide, and as near as fits at 320px.
- Give buttons `aria-label`s that say what tapping does or what's in the cell.
- **Help is required.** `help` is the full rules as an HTML string, shown in a HELP box under the table. Use `<h3>` headings (Goal, Playing, End or Scoring, plus whatever the game needs), short `<p>`s and `<ul>` lists, and a `<table>` only if it fits at 375px. Write for a person who has never played: how to win, what a turn is, how to do it on this page, how it ends and how it scores. Any house rule or variant this version uses goes in too. The rules in `core/` and the help must agree.
- Dice and cards: draw them with `web/games/dice.js` and `web/games/cards.js`. The core's cards are in `core/games/cards.h`.

## 5. Try it in the simulator

```powershell
uv run python tools/try_games.py <id>
```

It builds the core, then plays the game to the end in a hidden Chrome or Edge at 375x812, against a bot and between two tabs. It fails on script errors, sideways scrolling at any width from 320 to 560px, a page over 32 KB or with image files, buttons with no name, missing help, or a game that never ends. If a new game is reported as never ending, check that random presses can finish it at all.

Then look at `.pio/try/<id>.png`, which shows the game in Campfire, Desktop 95 and Night Mode, its end, and its help. There is no need to play whole games by hand. Preview the `sim` launch configuration only for what the picture can't show, such as a move that needs several taps. It runs with `--no-build`, so run `uv run pio run -e sim` first if the core has changed since the script ran.

## 6. Docs and commit

- [games.md](games.md): move the game from "Engine games" or "Ranked" to "Done" with phase 3c, and renumber the ranked list if it was there.
- [PLAN.md](../PLAN.md): update the status line and the next game in the phase 3c queue.
- [README.md](../README.md): add the game to the "So far" line.
- One commit per game, such as `Add Yacht with an odds bot (phase 3c)`, on `main`. Don't push or tag unless asked.
