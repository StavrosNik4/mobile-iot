# Firmware: NUCLEO-F401RE

Mbed OS **5.15.6** blinky, built with [PlatformIO](https://platformio.org) instead of Mbed Studio. Mbed Studio does not run reliably on Linux, and this project gives the same result.

The `platform_packages` line in `platformio.ini` pins `framework-mbed @ 6.51506.231105`, which is Mbed OS 5.15.6. Keep it pinned: without it PlatformIO uses Mbed OS 6, and OS 6 changes APIs such as `wait()` and `ThisThread::sleep_for`.

## Project layout

| File | Purpose |
|---|---|
| `src/main.cpp` | The program (official Mbed OS 5 blinky) |
| `platformio.ini` | Board, framework, pinned Mbed OS version, upload settings |
| `.mbedignore` | Skips Mbed OS features we don't use (networking, BLE, storage...). This keeps builds fast and avoids a broken nanostack file in PlatformIO's OS 5 package. Remove a line if you need that feature. |
| `TESTING.txt` | Step-by-step manual test checklist (with and without the board) |
| `sim/` | Renode simulator: `nucleo_f401re.repl` (board: STM32F4 model + LED on PA5, button on PC13), `machine.resc` (shared setup), `blinky.resc` (run: `renode sim/blinky.resc`), `debug.resc` (used by `pio debug`), `board_view.py` (live board picture: `python3 sim/board_view.py`). |
| `scripts/py3_compat.py` | Lets the old Mbed OS 5 build tools (which use `imp`/`distutils`) run on Python 3.12+. Runs automatically before each build. |

## Usage

```sh
cd firmware
pio run                 # build
./flash.sh              # build + flash the board (falls back to the USB drive); -m also opens the serial console
pio run -t upload       # flash over ST-Link (board plugged in via USB)
pio device monitor      # serial console, 9600 baud
python3 sim/board_view.py   # run in the simulator and show the board
pio debug --interface=gdb   # debug in the simulator (or VS Code: Run and Debug > PIO Debug)
pio debug -e nucleo_f401re_board --interface=gdb   # debug the real board over ST-Link
                                                   # (VS Code: "PIO Debug (nucleo_f401re_board)")
```

If `pio` is not on your PATH, use `~/.platformio/penv/bin/pio`.

If ST-Link upload fails, copy `.pio/build/nucleo_f401re/firmware.bin` onto the `NODE_F401RE` USB drive. This is the same drag-and-drop flashing that Mbed Studio does.
