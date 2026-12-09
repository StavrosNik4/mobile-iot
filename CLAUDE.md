# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Repository

A university mobile IoT project with two independent parts:

- `firmware/`: C++ firmware for the **NUCLEO-F401RE** board on **Mbed OS 5**.
- `mobile/`: Android app (Kotlin, Jetpack Compose, Gradle Kotlin DSL, package `com.example.iot_project`).

`slides/` (course PDFs, git-ignored) and `docs/notes.md` are reference material.

## Firmware

### Hard constraint: Mbed OS 5, not 6
The class uses Mbed Studio 1.5.0 with Mbed OS 5. Code must stay OS 5 compatible so it also builds in Mbed Studio. Use OS 5 APIs such as `thread_sleep_for(ms)`, `wait_ms()` and `ThisThread::sleep_for(uint32_t ms)`. Do not use OS 6 APIs such as chrono literals (`500ms`), `ThisThread::sleep_for(chrono)` or `BufferedSerial`-only patterns.

Mbed Studio is unreliable on Linux, so the project builds with **PlatformIO** (`~/.platformio/penv/bin/pio` if `pio` is not on PATH).

### Commands (run from `firmware/`)
```sh
pio run                  # build
pio run -t clean         # clean
pio run -t upload        # flash over ST-Link (board must be connected)
pio device list          # check the board is detected
pio device monitor       # serial console, 9600 baud
renode sim/blinky.resc   # run the built firmware.elf in the Renode simulator (no board needed)
```
There are no unit tests. Verification means a successful build, then the simulator, then flashing to hardware. Headless simulator check (runs 3 simulated seconds and logs LED changes): `renode --disable-gui --console --plain -e "include @sim/blinky.resc; pause; emulation RunFor \"00:00:03\"; quit"`. The simulated board (`sim/nucleo_f401re.repl`) is Renode's STM32F407 model with the Nucleo LED (PA5), button (PC13) and 84 MHz SysTick/TIM5 timing added, so peripherals beyond GPIO, timers and UART may not match the real F401. `firmware/TESTING.txt` has the manual test steps. The board may not be available, so don't assume an upload can be run.

### How the build works (non-obvious pieces)
- `platformio.ini` pins `platform_packages = platformio/framework-mbed @ 6.51506.231105`. In PlatformIO's version scheme that is Mbed OS **5.15.6**. Removing the pin silently switches to Mbed OS 6. The build log must show `framework-mbed @ 6.51506.231105 (5.15.6)`.
- `-D PIO_FRAMEWORK_MBED_RTOS_PRESENT` enables the full RTOS build, which matches Mbed Studio's default. Without it, PlatformIO builds bare-metal.
- `scripts/py3_compat.py` (`extra_scripts = pre:`) injects stand-ins for `imp` and `distutils` into `sys.modules`. The Mbed OS 5 build tools need both, but PlatformIO's Python is 3.13, where they were removed. The build crashes in `pio_mbed_adapter` without it.
- `.mbedignore` (patterns written as `mbed-os/...`) excludes networking, BLE, storage, TLS and similar features. PlatformIO's OS 5.15.6 package is missing a nanostack header, so building those features fails. Ignoring them also keeps builds fast. To use one of these features, remove its line and expect to fix that build.
- Upload uses `upload_protocol = stlink`. Fallback: copy `.pio/build/nucleo_f401re/firmware.bin` to the `NODE_F401RE` USB drive.

## Mobile app

Open `mobile/` in Android Studio, or use Gradle from `mobile/`. There is no system `java`, so for the command line set `JAVA_HOME=/usr/local/android-studio/jbr` (Android Studio's bundled JDK 25). The SDK is user-owned at `~/Android/Sdk` (`local.properties`). Don't run Android Studio with sudo: an earlier root run left an SDK in `/root` and root-owned, 777-permission files in `mobile/`.
```sh
./gradlew assembleDebug        # build
./gradlew test                 # unit tests
./gradlew connectedAndroidTest # instrumented tests (device/emulator)
./gradlew test --tests "com.example.iot_project.ExampleUnitTest"   # single test class
```
Dependency versions live in `mobile/gradle/libs.versions.toml`. minSdk 24, compileSdk/targetSdk 37, AGP 9 (built-in Kotlin, so there is no separate `kotlin-android` plugin).

`mobile/gradle.properties` turns on the build cache, configuration cache and parallel execution, and gives Gradle and Kotlin more heap. The build cache is the main win: a clean build takes about 3 s instead of about 10 s.
