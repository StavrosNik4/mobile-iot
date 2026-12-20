# Firmware: NUCLEO-F401RE

Firmware for the NUCLEO-F401RE, built with [PlatformIO](https://platformio.org) instead of Mbed Studio (Mbed Studio doesn't run reliably on Linux).

- **Mbed OS 6 is the main target**: [`ble/`](ble/README.md) is a separate Mbed OS 6.17 project, and the final BLE + sensor firmware will be built there.
- **Mbed OS 5.15.6** (this folder's `platformio.ini` + `src/`) is kept working as a fallback, with the `blink` and `ultrasonic` programs.

The `platform_packages` line in `platformio.ini` pins `framework-mbed @ 6.51506.231105`, which is Mbed OS 5.15.6. Keep it pinned: without it PlatformIO uses Mbed OS 6, and OS 6 changes APIs such as `wait()` and `ThisThread::sleep_for`.

## Project layout

| File | Purpose |
|---|---|
| `src/<program>/main.cpp` | One folder per program: `blink/` (official Mbed OS 5 blinky), `ultrasonic/` (HC-SR04 distance). Only one is built at a time. Shared code can go in `src/common/`, which is always built. |
| `flash.sh` | Build + flash a program: `./flash.sh ultrasonic` (`-m` serial monitor, `--sim` simulator, `-l` list) |
| `ble/` | **BLE test** (X-NUCLEO-IDB05A1 shield + nRF Connect): a separate PlatformIO project on **Mbed OS 6.17**, because the shield's driver only exists in OS 6. `./flash.sh ble -m`. See [`ble/README.md`](ble/README.md). |
| `ble_rgb/` | **BLE → RGB LED**: write a colour (`FF0000` …) from nRF Connect to an external RGB module on D5/D6/D9. Same Mbed OS 6 setup as `ble/`. `./flash.sh ble_rgb -m`. See [`ble_rgb/README.md`](ble_rgb/README.md). |
| `motion/` | **Motion controller**: Adafruit LSM9DS0 (accelerometer + gyroscope + compass) → pitch/roll/yaw/heading, 25 lines/s at **115200 baud**. B1 short = zero yaw, hold 2 s = compass calibration. Mbed OS 6, split into `lsm9ds0.*` / `orientation.*` / `main.cpp`. `./flash.sh motion -m`. Includes a **Python/OpenGL 3D viewer** for the PC (`motion/viewer/`). See [`motion/README.md`](motion/README.md). |
| `motion_ble/` | **Motion controller over BLE** (`IoT-Motion`): orientation notifications to the phone (25/s), commands (calibrations) and **game feedback** (RGB LED + buzzer patterns for point / life lost / game over / countdown / start) from the phone. Mbed OS 6. `./flash.sh motion_ble -m`. See [`motion_ble/README.md`](motion_ble/README.md). Builds; not yet tested on the board. |
| `scripts/select_program.py` | Chooses which `src/<program>/` is built (see "Programs" below) |
| `platformio.ini` | Board, framework, pinned Mbed OS version, upload settings |
| `.mbedignore` | Skips Mbed OS features we don't use (networking, BLE, storage...). This keeps builds fast and avoids a broken nanostack file in PlatformIO's OS 5 package. Remove a line if you need that feature. |
| `TESTING.txt` | Step-by-step manual test checklist (with and without the board) |
| `sim/` | Renode simulator: `nucleo_f401re.repl` (board: STM32F4 model + LED on PA5, button on PC13), `machine.resc` (shared setup), `blinky.resc` (run: `renode sim/blinky.resc`), `debug.resc` (used by `pio debug`), `board_view.py` (live board picture: `python3 sim/board_view.py`). |
| `scripts/py3_compat.py` | Lets the old Mbed OS 5 build tools (which use `imp`/`distutils`) run on Python 3.12+. Runs automatically before each build. |

## Usage

```sh
cd firmware
pio run                 # build
./flash.sh ultrasonic   # build + flash src/ultrasonic/ (falls back to the USB drive); -m also opens the serial console
./flash.sh blink --sim  # build src/blink/ and run it in the simulator
./flash.sh ble -m       # BLE test on the board (needs the shield; see ble/README.md)
./flash.sh -l           # list the programs
pio run -t upload       # flash over ST-Link (board plugged in via USB)
pio device monitor      # serial console, 9600 baud
python3 sim/board_view.py   # run in the simulator and show the board
pio debug --interface=gdb   # debug in the simulator (or VS Code: Run and Debug > PIO Debug)
pio debug -e nucleo_f401re_board --interface=gdb   # debug the real board over ST-Link
                                                   # (VS Code: "PIO Debug (nucleo_f401re_board)")
```

If `pio` is not on your PATH, use `~/.platformio/penv/bin/pio`.

If ST-Link upload fails, copy `.pio/build/nucleo_f401re/firmware.bin` onto the `NODE_F401RE` USB drive. This is the same drag-and-drop flashing that Mbed Studio does.

## Programs

Each folder in `src/` with a `main.cpp` is a separate program, so you can keep several (a blink test, a sensor test, the final BLE firmware) and choose one:

- **`./flash.sh <name>`** builds and flashes that program. Switching takes a few seconds, because only the program's own files are recompiled.
- **`PROGRAM=<name> pio run`** builds it with plain PlatformIO (add `-t upload` to flash too).
- **With no name** (`./flash.sh`, `pio run`, VS Code's buttons), the build uses `custom_program` in `platformio.ini` (currently `blink`). Changing that line makes PlatformIO do one full rebuild (about 15 s).

**To add a program**, create `src/<name>/main.cpp`. It shows up in `./flash.sh -l` straight away.

**Separate projects:** a folder like `ble/` with its own `platformio.ini` is also a program for `flash.sh` (`./flash.sh ble`). Use one when a program needs a different Mbed OS version or its own `mbed_app.json`. `ble/` needs both: Mbed OS 6 and the BLE shield config.

The simulator checks (`board_view.py --selftest`, `TESTING.txt` A6–A7) expect the blinking LED, so run them with `blink`.

**Mbed Studio** builds every `.cpp` in the project, so it would see several `main()` functions and fail to link. To open one program there, put only `src/<name>/` (and `src/common/`) into the Mbed Studio project.

