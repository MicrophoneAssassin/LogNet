"""Run the core's test suites side by side.

    uv run python tools/test.py                 every suite
    uv run python tools/test.py hub cribbage    only these

Each suite is built in a folder of its own under .pio/tests, since PlatformIO
can't run two at once in the same one. `pio test -e test` does the same work
one suite at a time.
"""

import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PIO = [sys.executable, "-m", "platformio"]
# Each suite's build also starts several compilers.
WORKERS = max(1, min(6, (os.cpu_count() or 4) // 4))


def run(suite):
    env = {**os.environ, "PLATFORMIO_BUILD_DIR": str(ROOT / ".pio" / "tests" / suite)}
    command = [*PIO, "test", "-e", "test", "-f", f"test_{suite}"]
    start = time.monotonic()
    done = subprocess.run(command, cwd=ROOT, env=env, text=True, encoding="utf-8", errors="replace",
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    warned = "warning:" in done.stdout
    ok = done.returncode == 0 and not warned
    summary = [line.strip("= ") for line in done.stdout.splitlines() if "test cases:" in line]
    if not ok:
        print(done.stdout)
    word = "ok" if ok else "WARNINGS" if warned and done.returncode == 0 else "FAILED"
    print(f"{word:8} {suite:14} {time.monotonic() - start:5.1f} s  {summary[-1] if summary else 'no tests ran'}", flush=True)
    return ok


def main():
    known = sorted(path.name.removeprefix("test_") for path in (ROOT / "test").glob("test_*"))
    suites = sys.argv[1:] or known
    if unknown := set(suites) - set(known):
        sys.exit(f"No such suite: {', '.join(sorted(unknown))}. There are: {', '.join(known)}")
    # Fetched once here, as suites starting together would trip over each other.
    if subprocess.run([*PIO, "pkg", "install", "-e", "test", "-s"], cwd=ROOT).returncode:
        sys.exit("The libraries did not install.")
    with ThreadPoolExecutor(WORKERS) as pool:
        sys.exit(0 if all(list(pool.map(run, suites))) else 1)


if __name__ == "__main__":
    main()
