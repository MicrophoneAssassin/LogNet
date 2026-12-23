# Bobtown: review brief

For a fresh review of Bobtown's camp and dungeon, written 2026-12-23. Delete this file once its findings are dealt with. The design is in [bobtown.md](bobtown.md).

## What to review

`git diff 7f6f54e..da7dd06`, which is four commits:

| Commit | What | Written by |
|---|---|---|
| `774f3e3` | Camp and kitchen (step 3) | Sonnet |
| `af0716d` | Three fixes to the camp, from an Opus review | Opus |
| `89a4a6f` | Dungeon rules, bot and balance (step 4a) | See below |
| `da7dd06` | Dungeon page, heroes, meals and rewards (step 4b) | Opus |

Step 4a was reviewed and rebalanced by Opus before it was committed. Step 4b has only been checked by the session that wrote it, so start there. Mancala (`7f6f54e`, just before this range) was also written by Sonnet, and this brief doesn't cover it.

## Start here

Noticed while writing this brief. The first three come from reading the code and have not been reproduced:

1. **A reward may be paid twice if only the table's save fails.** `Hub::settleDungeon()` in `core/hub.cpp` pays what the table owes without checking `dungeon_->saved()`. If the table's save fails, the world's succeeds and the power then goes, the table replays the step and may owe the same loot under a new id. The power-cut test fails every save after the cut, so it can't show this.
2. **A meal may be eaten by a delve that never began,** in the same way.
3. **The party list finds heroes by name.** `seatRow()` in `web/world/dungeon.js` can show the wrong hero if two people use the same name.
4. **Anyone can take over any hero** after a confirmation on their own phone. The owner isn't asked. That suits a lost phone, but is it what we want?

## Then

- **Rewards:** `Room::collect()`, `owe()` and `forget()` in `core/room.cpp`, and `World::pay()` in `core/world/world.cpp`.
- **Seats changing hands mid-delve:** `Dungeon::takeOver()` and `Room::sit()`, `leave()` and `freeSeat()`.
- **Shared code that every game uses:** `core/game.h` and `core/room.cpp` changed in step 4b, including when bots move and what "Your turn" means.
- **The page:** `web/world/dungeon.js`, by day, at night and in Night Mode.

## Checked so far

- All 16 suites passed on the final core code. `seats` failed once because of its own test helper, and passed after that was fixed.
- `test/test_delve` plays 12 delves and cuts the power at each save of the steps that pay anything, 138 cuts in all.
- Page checks passed for the shop, camp, dungeon, journal, Tic-Tac-Toe and Cribbage.
- One careful delve with two bots was played in a browser and won.

## Not checked

- **The ESP32 build.** `uv run pio run -e board` failed with "Failed to install Python dependencies into penv" before it reached our code. The cause is unknown.
- Page checks for Yacht, Farkle, Four in a Row, Mancala and 45s since step 4b.
- The mage's carved door on screen, a real phone, and the time saves take on the board.

## Changed on purpose

- The size limit for `web/world` in `tools/try_games.py` went from 128 to 160 KB. The pages are about 134 KB.
- Taking over a hero is on the Woods page, not in Config.
- Materials are counted but have no use yet.

## Running it

- `uv run python tools/test.py`, or with a suite's name, such as `delve`
- `uv run pio run -e sim`, then `uv run python tools/try_games.py dungeon`, then look at `.pio/try/dungeon.png`
- By hand: `uv run python sim/host.py --port 8055 --data <another folder>`. The saves in `.sim-data` are Casey's.
