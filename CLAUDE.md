# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Repository

A university mobile IoT project with two independent parts:

- `firmware/`: C++ firmware for the **NUCLEO-F401RE** board on **Mbed OS 5**, built with PlatformIO and runnable in the Renode simulator.
- `mobile/`: Android app (Kotlin, Jetpack Compose, Gradle Kotlin DSL, package `com.example.iot_project`).

The course exam needs an Android app and a firmware that **interact**, and you must be able to explain both.

`slides/` (git-ignored) holds the course PDFs: lectures `1`–`5` and `Practical class 01`–`16`. Most are password-protected, and the password is not stored in the repo, so ask the user for it. To read them, use pymupdf from the git-ignored `.venv`: `.venv/bin/python -I`, then `doc = pymupdf.open(path); doc.authenticate(pw); page.get_text()`. Some pages are images only; render them with `page.get_pixmap(dpi=60).save(...)` and look at the result. `slides/notes.md` is the summary of what the course teaches for the mobile side. It is git-ignored along with the rest of `slides/`, so it exists only on this machine.

## Firmware

### Hard constraint: Mbed OS 5, not 6
The class uses Mbed Studio 1.5.0 with Mbed OS 5, and code must still build there. Use OS 5 APIs such as `thread_sleep_for(ms)`, `wait_ms()` and `ThisThread::sleep_for(uint32_t ms)`. Don't use OS 6 APIs such as chrono literals (`500ms`), `ThisThread::sleep_for(chrono)` or `BufferedSerial`. Mbed Studio is unreliable on Linux, so the project uses **PlatformIO** instead.

`pio` must resolve to `~/.local/bin/pio`, a symlink to `~/.platformio/penv/bin/pio` (PlatformIO 6.2). `/usr/bin/pio` is a broken apt package (PlatformIO 4.3.4) that crashes with `AttributeError: ... resultcallback`. If a shell hits it, run `hash -r` or call `~/.platformio/penv/bin/pio` directly. No virtualenv is needed.

### Commands (run from `firmware/`)
```sh
pio run                                   # build -> .pio/build/nucleo_f401re/firmware.{elf,bin}
pio run -t clean
./flash.sh [-m]                           # build + flash the real board (ST-Link, else copy .bin to NODE_F401RE drive); -m opens the monitor
pio run -t upload                         # flash over ST-Link only (needs the board)
pio device monitor                        # serial console, 9600 baud
renode sim/blinky.resc                    # run firmware.elf in Renode (GUI monitor + USART2 window)
python3 sim/board_view.py                 # run in Renode with a live tkinter drawing of the board
python3 sim/board_view.py --selftest 3    # headless check: prints LED changes, exit 0 if it blinks
pio debug --interface=gdb                 # GDB against Renode (VS Code: Run and Debug > "PIO Debug")
```
There are no unit tests. Verify in this order: a successful build, then the headless simulator check (`--selftest`, or `renode --disable-gui --console --plain -e "include @sim/blinky.resc; pause; emulation RunFor \"00:00:03\"; quit"`), then the real board. Blinky should give LED changes about 500 ms apart in simulated time. `firmware/TESTING.txt` is the user-facing manual test checklist; keep it in sync when the workflow changes.

### Build configuration (non-obvious, don't "clean up")
- `platformio.ini` pins `platform_packages = platformio/framework-mbed @ 6.51506.231105`. In PlatformIO's version scheme that is Mbed OS **5.15.6**. Without the pin, the build silently uses Mbed OS 6. The build log must show `framework-mbed @ 6.51506.231105 (5.15.6)`.
- `-D PIO_FRAMEWORK_MBED_RTOS_PRESENT` gives the full RTOS build, matching Mbed Studio. Without it, PlatformIO builds bare-metal.
- `scripts/py3_compat.py` (`extra_scripts = pre:`) injects stand-ins for `imp` and `distutils.version.LooseVersion`/`distutils.spawn` into `sys.modules`. The Mbed OS 5 build tools import both, and PlatformIO's Python 3.13 no longer has them.
- `.mbedignore` (patterns written as `mbed-os/...`) excludes networking, BLE, storage, TLS and similar features. PlatformIO's 5.15.6 package is missing a nanostack header, so building those fails. Using one of them means removing its line and fixing that build.
- Debugging targets the **simulator**: `debug_tool = custom`, and `debug_server` launches Renode with `sim/debug.resc` (GDB on :3333, Renode monitor on :1234). `debug_init_cmds` mirror PlatformIO's built-in Renode config. To debug real hardware, delete the `debug_*` lines so PlatformIO falls back to ST-Link. `pio debug` rebuilds with `build_type = debug` into the same `.pio/build/nucleo_f401re/` directory.

### Simulator (`firmware/sim/`)
- `nucleo_f401re.repl`: Renode has no F401 model, so this reuses `platforms/cpus/stm32f4.repl` (F407) and adds LD2 on PA5, B1 on PC13 (inverted), and 84 MHz SysTick/TIM5. Without the 84 MHz override, Mbed's microsecond ticker runs about 8x slow. Peripherals beyond GPIO, timers and UART may not match a real F401.
- `machine.resc` is the shared setup: create the machine, load the `.repl`, `LoadELF $elf` in a `reset` macro. `$elf ?=` defaults to the PlatformIO build output, and callers may set it first. `blinky.resc` (interactive), `debug.resc` (GDB server, CPU halted until GDB continues) and `board_view.py` all include it.
- `board_view.py` (standard library only) starts Renode with `--disable-gui --port <free>` or attaches to one with `--attach [1234]`. It talks only through the monitor's telnet protocol: it polls `sysbus.gpioPortA.UserLED State` and `machine ElapsedVirtualTime`, sends `sysbus.gpioPortC.UserButton Press/Release` and `machine Reset`, and exposes USART2 through `emulation CreateServerSocketTerminal`. Renode's log goes to `.pio/board_view_renode.log`.
- Renode 1.17.1 is installed at `~/.local/opt/renode`, with `renode` symlinked in `~/.local/bin`. The first run downloads an STM32F40x SVD, which is cached in `~/.config/renode`. WARNING lines about `rcc`, `flash_controller` and `nvic` are expected.
- Testing debug from a non-interactive shell: `pio debug --interface=gdb` needs a TTY (it fails with `PermissionError` on stdin). Instead, start `renode --disable-gui --plain --port 1234 sim/debug.resc` and run `~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-gdb -batch -x <script> .pio/build/nucleo_f401re/firmware.elf` with `target extended-remote localhost:3333` / `load` / `tbreak main` / `monitor start` / `continue`. GDB 8.3 hits an internal assertion on `kill` at the end of a batch session; that's harmless.

## Mobile app

### Hard constraint: stay within the course scope
`slides/notes.md` lists the Kotlin and Android features the course taught. Use only those, so the student can explain every line at the exam. Before adding a library, API or pattern, check that it's in the "Allowed toolset" section. If it isn't (for example Room, Flow/StateFlow, Hilt, Ktor, WorkManager), propose it to the user and wait for approval. Prefer the course's patterns:
- View Binding, RecyclerView + Adapter/ViewHolder
- Intents, Fragments + Navigation/Safe Args
- ViewModel + LiveData, `viewModelScope.launch` coroutines
- Retrofit + Moshi, Coil
- JUnit 4 unit tests

The course never shows Android BLE code; it covers only BLE/GATT theory. If the phone↔board link needs it, keep it minimal and tie it to GATT terms (service, characteristic, notification).

**Open decision on the UI toolkit:** the course uses XML layouts + Views only, but `mobile/` is currently a Jetpack Compose template. The user hasn't chosen between migrating to XML Views and keeping Compose for the UI. Ask which toolkit to use before building new screens, and don't migrate on your own. The trade-offs are in `slides/notes.md`.

The practicals use old Groovy `build.gradle` files with `kotlin-android`/`kapt`. Translate their dependencies into `gradle/libs.versions.toml` + `build.gradle.kts`; don't copy them verbatim.

### Build
Build in Android Studio, or with Gradle from `mobile/`. There's no system `java`, so set `JAVA_HOME=/usr/local/android-studio/jbr` (bundled JDK 25, which matches `gradle-daemon-jvm.properties`). Also set `ANDROID_HOME=$HOME/Android/Sdk`: `local.properties` points at `/root/Android/Sdk`, and with `ANDROID_HOME` set the build works without editing it (verified).
```sh
./gradlew assembleDebug
./gradlew test                                                      # unit tests
./gradlew test --tests "com.example.iot_project.ExampleUnitTest"    # single test class
./gradlew connectedAndroidTest                                      # instrumented (device/emulator)
```
- SDK: a user-owned SDK lives at `~/Android/Sdk` (platform 37, build-tools 36, platform-tools). Android Studio has been run as root. That rewrites `local.properties` to `sdk.dir=/root/Android/Sdk`, which the user account can't read, and leaves root-owned, mode-777 files in `mobile/`. If a command-line build can't find the SDK, check `local.properties`.
- AGP 9 with built-in Kotlin, so there's no `kotlin-android` plugin. minSdk 24, compile/target SDK 37. Versions live in `gradle/libs.versions.toml`.
- `gradle.properties` turns on the build cache (the main speedup: a clean build takes about 3 s instead of about 10 s), configuration cache, parallel execution, and larger Gradle/Kotlin daemon heaps.
