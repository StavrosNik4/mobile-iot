# mobile-iot

A university project for the *Mobile IoT Programming* course: an **Android app** that talks to an **embedded firmware** running on an STM32 board. The exam asks for both parts and for them to work together, so every piece of code here has to be explainable with the course material.

> Status: early setup. The firmware is a working blinky (tested on the board) and the app is still a template. The phone and the board will talk over **Bluetooth Low Energy**. The board gets an **X-NUCLEO-IDB05A1** BLE shield. A BLE test program you can try with the nRF Connect app is in [`firmware/ble/`](firmware/ble/README.md) (Mbed OS 6). The final data format is still to be decided (see the BLE section in [`CLAUDE.md`](CLAUDE.md)).

## What's in here

| Folder | What it is | Tech | Start here |
|---|---|---|---|
| [`firmware/`](firmware/) | Code for the **NUCLEO-F401RE** board | C++, Mbed OS 6 (+ Mbed OS 5 fallback), PlatformIO, Renode simulator | [`firmware/README.md`](firmware/README.md) |
| [`mobile/`](mobile/) | The Android app | Kotlin, Android Studio, Gradle | [`mobile/README.md`](mobile/README.md) |
| [`docs/`](docs/) | Course-scope notes ([`slides.md`](docs/slides.md)), the lab sensor guide ([`sensors.md`](docs/sensors.md)) and scratch notes ([`notes.md`](docs/notes.md)) | | Read the first two before adding app features or wiring sensors |
| `slides/`, `guides/` | Course PDFs and the lab's sensor-kit PDFs (git-ignored, not in the repo) | | Ask a team member |

## Setting up a new machine

These steps are for Linux (Ubuntu). You only need the tools for the part you work on.

**Firmware**
1. **PlatformIO:** install VS Code and its **PlatformIO IDE** extension. The extension installs PlatformIO Core in `~/.platformio`. To use `pio` in a terminal too, add it to your PATH:
   ```sh
   mkdir -p ~/.local/bin && ln -s ~/.platformio/penv/bin/pio ~/.local/bin/pio
   ```
   If `~/.local/bin` didn't exist before, log out and back in so it's on your PATH. Don't `apt install platformio`, because that version is too old and crashes. You don't download anything else by hand: the first `pio run` fetches the pinned platform (`ststm32 @ 20.1.0`), the compiler and Mbed OS 5.15.6.
2. **USB access to the board** (ST-Link), so you can flash and debug without `sudo`:
   ```sh
   curl -fsSL https://raw.githubusercontent.com/platformio/platformio-core/develop/platformio/assets/system/99-platformio-udev.rules | sudo tee /etc/udev/rules.d/99-platformio-udev.rules
   sudo udevadm control --reload-rules && sudo udevadm trigger
   ```
   Unplug and replug the board afterwards.
3. **Renode 1.17.1** (the simulator) must be in `~/.local/opt/renode`, because `platformio.ini` looks for it there:
   ```sh
   mkdir -p ~/.local/opt/renode
   curl -fL https://github.com/renode/renode/releases/download/v1.17.1/renode-1.17.1.linux-portable.tar.gz | tar -xz --strip-components=1 -C ~/.local/opt/renode
   ln -s ~/.local/opt/renode/renode ~/.local/bin/renode
   ```
4. **tkinter** for the board picture (`sim/board_view.py`): `sudo apt install python3-tk`.

Check that everything works: `cd firmware && pio run && python3 sim/board_view.py --selftest 3`. The last line should be `LED toggles: 6` or `7`.

**Mobile app**
1. **Android Studio** (a recent version: the project uses AGP 9). Install it somewhere your user owns and **never run it with `sudo`**. It comes with its own JDK.
2. In Android Studio's SDK Manager, install **SDK Platform 37**.
3. To test on a phone (BLE needs a real one), turn on USB debugging on the phone. If `adb devices` says `no permissions`, run `sudo apt install android-sdk-platform-tools-common`, then replug the phone.

## Quick start

**Firmware** (you don't need the board, because there's a simulator):
```sh
cd firmware
pio run                      # build
python3 sim/board_view.py    # run in the simulator, with a picture of the board
./flash.sh ultrasonic        # build + flash one program to the real board (./flash.sh -l lists them)
./flash.sh ble -m            # BLE test with the shield + nRF Connect (firmware/ble/README.md)
./flash.sh ble_rgb -m        # BLE → RGB LED colour from the phone (firmware/ble_rgb/README.md)
./flash.sh motion -m         # motion controller: LSM9DS0 tilt/rotation, 115200 baud (firmware/motion/README.md)
                             # + 3D PC viewer: firmware/motion/viewer/README.md
./flash.sh motion_ble -m     # the game controller: motion over BLE + LED/buzzer feedback (firmware/motion_ble/README.md)
```

**Mobile app:** open the `mobile/` folder in Android Studio and press Run. See [`mobile/README.md`](mobile/README.md) for the command line.

## Rules that are easy to miss

- **The firmware targets Mbed OS 6** (the BLE shield's driver and the course's BLE example need it). The new work lives in OS 6 projects such as [`firmware/ble/`](firmware/ble/). The older **Mbed OS 5** project (`firmware/src/`) is kept as a fallback in case the course requires OS 5, so don't break it. Each `platformio.ini` pins its Mbed OS version; don't remove those pins.
- **The app should only use what the course taught**: XML/Views, View Binding, RecyclerView, intents, Fragments + Navigation, ViewModel + LiveData, coroutines, Retrofit + Moshi, Coil, and JUnit. Check with the team before adding other libraries such as Room, Flow, Hilt or Ktor. The app started from a **Compose** template, and whether to switch to XML (as in the course) or keep Compose **is still open**. Agree on it before building screens.
- Each folder is its own project. Open `firmware/` in VS Code (for PlatformIO) and `mobile/` in Android Studio, not the repo root.

[`CLAUDE.md`](CLAUDE.md) has the full technical notes: build quirks, simulator details and toolchain paths.
