# mobile-iot

A university project for the *Mobile IoT Programming* course: an **Android app** that talks to an **embedded firmware** running on an STM32 board. The exam asks for both parts and for them to work together, so every piece of code here has to be explainable with the course material.

> Status: early setup. The firmware is a working blinky and the app is a template. The way the phone and the board will talk to each other is not decided yet.

## What's in here

| Folder | What it is | Tech | Start here |
|---|---|---|---|
| [`firmware/`](firmware/) | Code for the **NUCLEO-F401RE** board | C++, Mbed OS 5, PlatformIO, Renode simulator | [`firmware/README.md`](firmware/README.md) |
| [`mobile/`](mobile/) | The Android app | Kotlin, Android Studio, Gradle | [`mobile/README.md`](mobile/README.md) |
| `docs/` | Scratch notes | | |
| `slides/` | Course PDFs and the course-scope notes (git-ignored, not in the repo) | | Ask a team member |

## Quick start

**Firmware** (you don't need the board, because there's a simulator):
```sh
cd firmware
pio run                      # build
python3 sim/board_view.py    # run in the simulator, with a picture of the board
./flash.sh                   # build + flash the real board (plugged in over USB)
```

**Mobile app:** open the `mobile/` folder in Android Studio and press Run. See [`mobile/README.md`](mobile/README.md) for the command line.

## Rules that are easy to miss

- **Firmware must stay on Mbed OS 5** (not 6), because the course uses Mbed Studio 1.5.0 with OS 5 and the code must build there too. `platformio.ini` pins the version; don't remove that pin.
- **The app should only use what the course taught**: XML/Views, View Binding, RecyclerView, intents, Fragments + Navigation, ViewModel + LiveData, coroutines, Retrofit + Moshi, Coil, and JUnit. Check with the team before adding other libraries such as Room, Flow, Hilt or Ktor.
- Each folder is its own project. Open `firmware/` in VS Code (for PlatformIO) and `mobile/` in Android Studio, not the repo root.

[`CLAUDE.md`](CLAUDE.md) has the full technical notes: build quirks, simulator details and toolchain paths.
