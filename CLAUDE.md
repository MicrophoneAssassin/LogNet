# LogNet

An offline game hub for an ESP32-S3, with a PC simulator. Start with [PLAN.md](PLAN.md) for where things stand and [docs/design.md](docs/design.md) for decisions.

- Adding a game: follow [docs/adding-a-game.md](docs/adding-a-game.md). The queue is in PLAN.md, phase 3c.
- Tests: `uv run python tools/test.py`, or with a suite's name, such as `cribbage`, for just that one. Page checks: `uv run python tools/try_games.py <id>`, then look at `.pio/try/<id>.png`. Build the simulator with `uv run pio run -e sim` before previewing the `sim` launch configuration, which skips the build.
- Versions are pinned on purpose (see docs/hardware.md, "Toolchain"). Don't upgrade them as a side effect.
- Commit to `main`, one change per commit. Don't push or tag unless asked.
