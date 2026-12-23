# LogNet hardware and toolchain

Part of the [roadmap](../PLAN.md).

## Hardware

- 3x Hosyond ESP32-S3 N16R8 (16 MB flash, 8 MB octal PSRAM), expected around Christmas 2026. Use one for development, one for camp, one as a flashed spare.
- Ports: `COM` (UART) for flashing and serial, `USB` (native). Either can take power.
- Onboard WS2812 LED on GPIO 48, checked on the first board. Pin is one constant. **Off at boot.**
- GPIO 35, 36 and 37 belong to the octal PSRAM. Don't use them.
- Web clients: iPhone and Android phones. The web games don't need to support the handhelds' browsers.
- Handhelds: Anbernic RG405M (Android) and Anbernic RG40XXH (MuOS). They only join the Wi-Fi for RetroArch netplay.
- Power: Anker PowerCore Essential 20000 (Amazon B07S829LBX) to start. See "Power".
- No deadline. The first trip is a while off.

## Toolchain

Checked 2026-12-20. Pin exact versions; don't track "latest" or "stable".

- pioarduino platform `55.03.313` (Arduino core 3.3.13). Core 4.0.0 is newer, but the web server libraries only state support for 2.x and 3.x.
- `ESP32Async/ESPAsyncWebServer` 3.12.1 and `ESP32Async/AsyncTCP` 3.6.1. Their docs don't name the S3 specifically, so prove this early in phase 4.
- PlatformIO in a project virtual environment made with `uv`. The simulator and tests use Python 3.15; board builds need 3.12, see below.
- PC compiler for tests and the simulator: WinLibs GCC 16.2.0, installed with winget. PC builds use PlatformIO's `native` platform 1.2.1 and ArduinoJson 7.4.3.

The board settings are in the `board` environment of [platformio.ini](../platformio.ini), and the flash layout is in [partitions.csv](../partitions.csv): two 3 MB app slots, 1 MB for saves and about 9 MB for the web files. Saved games and notes must survive a web file update, so they have their own partition.

Build and flash from PowerShell, because Espressif's installer refuses to run in Git Bash. Use Python 3.12 for the board, as in the command below: `littlefs-python`, which the platform needs, had no Windows build for 3.15 on 2026-12-20. The simulator and tests stay on 3.15.

WebSocket care: call `cleanupClients()` about once a second and `Hub::tick()` about ten times, close a client whose queue is full instead of discarding messages (it reconnects and gets everything afresh), and handle game messages on one task.

`Host::status()` fills the Task Manager: heap and PSRAM from `ESP.getHeapSize()`, `getFreeHeap()`, `getPsramSize()` and `getFreePsram()`, storage from the saves partition, the chip temperature from `temperatureRead()`, and the restart reason from `esp_reset_reason()` in plain words. "Brownout" there points at the power bank. Leave out any reading that fails.

The Wi-Fi password lives in `firmware/secrets.h`, which Git ignores. Copy `firmware/secrets.example.h` to make it. Without a password the network is open, for the hub and the hardware test alike. After changing it, upload the firmware again.

## Flash the hub

Either port works: `COM` or `USB`. Find the board's port with `uvx --from platformio==6.2.0 pio device list`, and use it in place of `COM7`.

1. Upload the firmware:

```powershell
uvx --python 3.12 --from platformio==6.2.0 pio run -e board -t upload --upload-port COM7
```

2. Upload the web files. Do this again whenever anything in `web/` changes. It leaves saved games and notes alone:

```powershell
uvx --python 3.12 --from platformio==6.2.0 pio run -e board -t uploadfs --upload-port COM7
```

3. Watch the log, then press the reset button to see it from the start. `Ctrl+C` leaves:

```powershell
uvx --python 3.12 --from platformio==6.2.0 pio device monitor -e board --port COM7
```

A good start says `Saves: OK`, `Web files:` with a count, `Wi-Fi: LogNet, http://192.168.4.1` and `Ready`, with no `FAIL`.

4. Join the `LogNet` Wi-Fi on a phone and open `http://192.168.4.1` in its browser.

`Saves: FAIL` means the saves partition holds something that can't be read. The hub leaves it alone, runs without saving, and shows "Not saving!" once something fails to save. It formats only a blank partition. To start over, first copy the old contents to a file, then erase the partition and press reset. The bare hardware test below still formats a partition it can't read, so don't run it on a board whose saves you want. **Erasing loses every saved game, note and Bobtown trip on the board.**

```powershell
uvx esptool==5.6.0 --port COM7 read-flash 0x610000 0x100000 saves-backup.bin
```

```powershell
uvx esptool==5.6.0 --port COM7 erase-region 0x610000 0x100000
```

## Bare hardware test

Run this on each new board before the hub. `firmware/hardware_test.cpp` checks flash, PSRAM and saves, times every bot on the chip, then serves a page with a WebSocket ping and a button for each possible LED pin.

1. Optional: put a password in `firmware/secrets.h`. Without one, the network is open.
2. Plug a cable into the port marked `COM`, then upload and watch the results:

```powershell
uvx --python 3.12 --from platformio==6.2.0 pio run -e hardware_test -t upload -t monitor
```

3. Join the `LogNet` Wi-Fi on a phone and open `http://192.168.4.1`. Try Ping, then the LED buttons, and note which pin lights up.
4. Pull the plug and start it again. The start number should go up by one.

Press the board's reset button to see the results again. `Ctrl+C` leaves the monitor.

| Line | Good result |
|---|---|
| Chip | ESP32-S3, 2 cores, 240 MHz |
| Flash | 16 MB OK |
| PSRAM | nearly 8 MB tested, 0 wrong words OK |
| Saves | OK, and one higher after each restart |
| Bot | one line for each of the six games, none with FAIL |
| Stack never used | well above 0; note the number |
| Wi-Fi | `LogNet, http://192.168.4.1` |

Results from the first board, 2026-12-22:

- Chip, flash, PSRAM and saves were all OK. The start number went up after each reset and after pulling the plug.
- The web page, WebSocket and LED buttons worked from a phone, on an open network. The LED is on pin 48.
- The slowest bot choice was 82 ms, in Four in a Row. The others stayed under 20 ms.
- With Wi-Fi compiled in, 4,784 bytes of the stack were never used, and about 309 KB of RAM was free before Wi-Fi started.
- The USB chip is a CH343, and Windows already had a driver for it.

If it goes wrong:

- **No new port** in `uvx --from platformio==6.2.0 pio device list` after plugging in: try another cable, since some only charge, then look in Device Manager for a device without a driver. The driver depends on the board's USB chip, usually a CH343 or CP210x.
- **The wrong port is used:** add `--upload-port COM7 --monitor-port COM7`, with the board's port.
- **Upload can't connect:** hold `BOOT`, tap `RST`, let go of `BOOT`, and upload again.
- **PSRAM not found:** check that the module is marked N16R8.

## Power

Two unknowns need measuring: how much the board draws, and whether the Anker stays on at that draw.

- Rough estimate, not measured: 0.5-0.7 W, which would give the 20,000 mAh bank around 3-5 days.
- Test the Anker before buying anything. Run it overnight with no phones connected, which is the worst case.
- If it shuts off, try its low-current mode if it has one, then a small USB keep-alive load, then a bank with a true "always on" mode (Voltaic is the lead, not yet verified).
- TX power has Low / Medium / High. Treat it as a range setting until measurements show it saves power. Lower draw can also make shutoff more likely.
- An inline USB power meter is already bought and arrives with the boards. Check that it reads low currents accurately before trusting the overnight numbers.
