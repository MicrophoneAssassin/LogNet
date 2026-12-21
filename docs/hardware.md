# LogNet hardware and toolchain

Part of the [roadmap](../PLAN.md).

## Hardware

- 3x Hosyond ESP32-S3 N16R8 (16 MB flash, 8 MB octal PSRAM), expected around Christmas 2026. Use one for development, one for camp, one as a flashed spare.
- Ports: `COM` (UART) for flashing and serial, `USB` (native). Either can take power.
- Onboard WS2812 LED on GPIO 48, on some boards GPIO 38. Pin is one constant. **Off at boot.**
- GPIO 35, 36 and 37 belong to the octal PSRAM. Don't use them.
- Web clients: iPhone and Android phones. The web games don't need to support the handhelds' browsers.
- Handhelds: Anbernic RG405M (Android) and Anbernic RG40XXH (MuOS). They only join the Wi-Fi for RetroArch netplay.
- Power: Anker PowerCore Essential 20000 (Amazon B07S829LBX) to start. See "Power".
- No deadline. The first trip is a while off.

## Toolchain

Checked 2026-12-20. Pin exact versions; don't track "latest" or "stable".

- pioarduino platform `55.03.313` (Arduino core 3.3.13). Core 4.0.0 is newer, but the web server libraries only state support for 2.x and 3.x.
- `ESP32Async/ESPAsyncWebServer` 3.12.1 and `ESP32Async/AsyncTCP` 3.6.1. Their docs don't name the S3 specifically, so prove this early in phase 4.
- PlatformIO in a project virtual environment made with `uv`. pioarduino lists Python 3.15, which is installed.
- PC compiler for tests and the simulator: WinLibs GCC 16.2.0, installed with winget. PC builds use PlatformIO's `native` platform 1.2.1 and ArduinoJson 7.4.3.

Board settings that matter:

```ini
board_build.arduino.memory_type = qio_opi
board_build.flash_mode = qio
board_upload.flash_size = 16MB
board_build.filesystem = littlefs
board_build.partitions = partitions.csv
build_flags = -DBOARD_HAS_PSRAM
```

Partitions: two 3 MB app slots, and most of the remaining ~10 MB as LittleFS. Saved games and notes must survive a web file update, so keep them in a separate small partition.

WebSocket care: call `cleanupClients()` about once a second and `Hub::tick()` about ten times, close a client whose queue is full instead of discarding messages (it reconnects and gets everything afresh), and handle game messages on one task.

`Host::status()` fills the Task Manager: heap and PSRAM from `ESP.getHeapSize()`, `getFreeHeap()`, `getPsramSize()` and `getFreePsram()`, storage from the saves partition, the chip temperature from `temperatureRead()`, and the restart reason from `esp_reset_reason()` in plain words. "Brownout" there points at the power bank. Leave out any reading that fails.

The Wi-Fi password lives in a file that Git ignores, with an example file committed.

## Power

Two unknowns need measuring: how much the board draws, and whether the Anker stays on at that draw.

- Rough estimate, not measured: 0.5-0.7 W, which would give the 20,000 mAh bank around 3-5 days.
- Test the Anker before buying anything. Run it overnight with no phones connected, which is the worst case.
- If it shuts off, try its low-current mode if it has one, then a small USB keep-alive load, then a bank with a true "always on" mode (Voltaic is the lead, not yet verified).
- TX power has Low / Medium / High. Treat it as a range setting until measurements show it saves power. Lower draw can also make shutoff more likely.
- An inline USB power meter is already bought and arrives with the boards. Check that it reads low currents accurately before trusting the overnight numbers.
