# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Repository

A university mobile IoT project with two independent parts:

- `firmware/`: C++ firmware for the **NUCLEO-F401RE** board on **Mbed OS 5**, built with PlatformIO and runnable in the Renode simulator.
- `mobile/`: Android app (Kotlin, Jetpack Compose, Gradle Kotlin DSL, package `com.example.iot_project`).

The course exam needs an Android app and a firmware that **interact**, and you must be able to explain both.

`docs/` (git-tracked) holds the project's own notes:
- `slides.md`: what the course slides teach for the mobile side, i.e. the allowed toolset (see "Mobile app" below).
- `sensors.md`: the lab sensors on the Nucleo (see `guides/` below).
- `notes.md`: the team's free-form scratch notes. Don't restructure it unless asked.

`slides/` (git-ignored) holds the course PDFs: lectures `1`–`5` and `Practical class 01`–`16`. The local copies have had their password removed. If a fresh download from the course site is locked, ask the user for the password, which is not stored in the repo. To read them, use pymupdf from the git-ignored `.venv`: `.venv/bin/python -I`, then `doc = pymupdf.open(path); page.get_text()`. Some pages are images only; render them with `page.get_pixmap(dpi=60).save(...)` and look at the result. `docs/slides.md` (git-tracked) is the summary of what the course teaches for the mobile side.

`guides/` (also git-ignored, so local only) holds the lab's Elegoo sensor-kit PDFs, which are written for an Arduino UNO. **`docs/sensors.md`** (git-tracked) translates them to the NUCLEO-F401RE + Mbed OS 5. It has a pin/PWM-timer table, 3.3 V rules, and tested-to-compile code for each module. Read it before wiring a sensor or writing sensor code, and mark a sensor "✓ tested on board" there once it works on the real board.

## Phone ↔ board link: Bluetooth Low Energy

The link will be **BLE** (decided 2026-12-10). Lecture 4, "Communication Protocols", pages 10–18, covers it, but only the theory. Still undecided: which BLE shield or module goes on the board (the F401RE has no radio), the Mbed BLE library, and whether the professor gives Android sample code. When those are known, update this section.

### Course concepts (the exam asks about these, so use the same terms in code and comments)
- **BLE vs Classic Bluetooth**: they are separate radios and can't talk to each other, though one device can have both. BLE trades bandwidth for power. It draws 0.01–0.5 W against Classic's 1 W reference, with a peak current under 15 mA. Air rate is 125 kbit/s–2 Mbit/s, application throughput 0.27–1.37 Mbit/s, and range is under 100 m. Security is AES-128 CCM. BLE can't carry voice.
- **Discovery**: the advertiser sends `ADV_IND` packets on the 3 advertising channels (37, 38, 39) once per *advertising interval*, plus a random delay of 0–10 ms to avoid repeated collisions. The scanner listens for a *scan window* once every *scan interval*. Because of this, how long discovery takes is random, and it depends on those three parameters.
- **Connection**: scanner → initiator sends `CONNECT_REQ` → advertiser replies `CONNECT_RSP`. After that, the initiator is the **GAP Central / GATT Client** (master) and the advertiser is the **GAP Peripheral / GATT Server** (slave).
- **Stack**: Controller (PHY, Link Layer) ↔ HCI ↔ Host (L2CAP, then ATT + SMP, then GATT + GAP) ↔ Application.
- **GATT**:
  - The *server* holds the data. The *client* starts requests.
  - A *characteristic* is one value, a *service* is a group of related characteristics, and a *descriptor* is metadata about a characteristic (for example units or min/max).
  - Services, characteristics and descriptors are all *attributes*, and each one is identified by a **UUID**. The SIG reserves the range `xxxxxxxx-0000-1000-8000-00805F9B34FB` for standard attributes, and anything custom uses a random 128-bit UUID.
  - The client discovers what the server offers with commands: all primary services, a service by UUID, characteristics of a service, a characteristic by UUID, and the descriptors of a characteristic.
- **Notification vs indication**: the server pushes a value when it changes, so the client doesn't have to poll, and the server's radio can stay off between updates. An *indication* is the same thing, but the client must confirm it received it.

### Design rules for this project
- **The board is the Peripheral/Server and the phone is the Central/Client.** The board advertises and owns all characteristics. The phone scans, connects, discovers services, and then reads, writes or subscribes.
- Values from the board (sensor readings, button presses) go in **notify** characteristics; don't have the phone poll for them. Commands from the phone (LED on/off and so on) go in **writable** characteristics. Use indications only when delivery has to be confirmed.
- **Define the GATT table once.** Write the service and characteristic UUIDs, their properties, and their byte format in one table (put it in this file once it exists). Copy it exactly into both the firmware and the app. Custom UUIDs must be random 128-bit values outside the SIG base. Standard SIG ones are fine when they fit, for example Environmental Sensing service `0x181A` with the Temperature characteristic `0x2A6E`, or Battery `0x180F`/`0x2A19`.
- Write the **byte format** down exactly: type, size, scaling and endianness. BLE uses little-endian. For example: "int16 LE, hundredths of °C". Firmware and app bugs often come from disagreeing about this.
- To get notifications, the client must write `0x0001` to the characteristic's **CCCD**, the Client Characteristic Configuration Descriptor `0x2902`. The firmware has to add that descriptor to every notify characteristic (Mbed's BLE API does this automatically for NOTIFY properties). The slides don't cover this, but nothing works without it.
- **Test with nRF Connect first.** It's a free phone app from Nordic that scans, connects, and reads/writes/subscribes to any characteristic. Check the firmware's GATT table with it before the app exists, so failures can be traced to one side.

### Firmware side
- `.mbedignore` currently excludes BLE (`mbed-os/features/FEATURE_BLE/*`) and, on a separate line, `mbed-os/features/nanostack/*`. Enabling BLE means removing the BLE line and fixing the build. Leave the nanostack line in unless the BLE build actually needs it, because that package is missing a header. The shield's driver library has to work with Mbed OS 5.15. Use the Mbed OS 5 BLE API (`BLE::Instance()`, `GattService`, `GattCharacteristic`, `ble.gap()` advertising), not the OS 6 one.
- **Renode can't simulate the BLE shield.** BLE code is tested only on the real board, using `./flash.sh`. Keep the sensor and actuator logic separate from the BLE code so it can still run in the simulator.

### App side
- None of this Android code is in the course, so keep it minimal and explain it in GATT terms:
  - `BluetoothManager` → `BluetoothAdapter` → `BluetoothLeScanner` (filter by the service UUID)
  - `device.connectGatt(...)`, then a `BluetoothGattCallback`: `onConnectionStateChange` → `discoverServices()` → `onServicesDiscovered` → read/write → `setCharacteristicNotification` + CCCD write → `onCharacteristicChanged`
- **Permissions** (runtime permission requests aren't in the course either, but they're required):
  - API 31+ (Android 12+): `BLUETOOTH_SCAN` and `BLUETOOTH_CONNECT`, requested at runtime.
  - API ≤ 30: `BLUETOOTH`, `BLUETOOTH_ADMIN` and `ACCESS_FINE_LOCATION`, because scanning needs location on those versions.
  - minSdk is 24, so the manifest needs both sets, using `android:maxSdkVersion="30"` on the old ones.
- **Android allows only one GATT operation at a time.** Wait for each callback before starting the next read, write or descriptor write.
- API 33 added new `writeCharacteristic`/`writeDescriptor`/`onCharacteristicChanged` overloads and deprecated the old ones. minSdk is 24, so either the old ones or a version check is needed.
- GATT callbacks run on a background thread. Use `LiveData.postValue(...)` from a ViewModel, which is the course pattern, instead of `.value =`.
- BLE needs a **real phone**; the emulator isn't enough.

## Firmware

### Hard constraint: Mbed OS 5, not 6
The class uses Mbed Studio 1.5.0 with Mbed OS 5, and code must still build there. Use OS 5 APIs such as `thread_sleep_for(ms)`, `wait_ms()` and `ThisThread::sleep_for(uint32_t ms)`. Don't use OS 6 APIs such as chrono literals (`500ms`), `ThisThread::sleep_for(chrono)` or `BufferedSerial`. Mbed Studio is unreliable on Linux, so the project uses **PlatformIO** instead.

`pio` must resolve to `~/.local/bin/pio`, a symlink to `~/.platformio/penv/bin/pio` (PlatformIO 6.2). `/usr/bin/pio` is a broken apt package (PlatformIO 4.3.4) that crashes with `AttributeError: ... resultcallback`. If a shell hits it, run `hash -r` or call `~/.platformio/penv/bin/pio` directly. No virtualenv is needed.

### Commands (run from `firmware/`)
```sh
pio run                                   # build -> .pio/build/nucleo_f401re/firmware.{elf,bin}
pio run -t clean
./flash.sh [PROGRAM] [-m|--sim|-l]        # build + flash src/PROGRAM/ (ST-Link, else copy .bin to NODE_F401RE drive); -m monitor, --sim Renode, -l list
PROGRAM=ultrasonic pio run                # build one program with plain pio
pio run -t upload                         # flash over ST-Link only (needs the board)
pio device monitor                        # serial console, 9600 baud
renode sim/blinky.resc                    # run firmware.elf in Renode (GUI monitor + USART2 window)
python3 sim/board_view.py                 # run in Renode with a live tkinter drawing of the board
python3 sim/board_view.py --selftest 3    # headless check: prints LED changes, exit 0 if it blinks
pio debug --interface=gdb                 # GDB against Renode (VS Code: Run and Debug > "PIO Debug")
pio debug -e nucleo_f401re_board --interface=gdb   # GDB on the real board over ST-Link
```
There are no unit tests. Verify in this order: a successful build, then the headless simulator check (`--selftest`, or `renode --disable-gui --console --plain -e "include @sim/blinky.resc; pause; emulation RunFor \"00:00:03\"; quit"`), then the real board. Blinky should give LED changes about 500 ms apart in simulated time. `firmware/TESTING.txt` is the user-facing manual test checklist; keep it in sync when the workflow changes.

### Build configuration (non-obvious, don't "clean up")
- **Programs:** each `src/<name>/main.cpp` is a separate program (`blink`, `ultrasonic`). `scripts/select_program.py` (pre-script) sets `SRC_FILTER` to `+<name/> +<common/>`. The name comes from the `PROGRAM` env var, or else `custom_program` in `[env]` (default `blink`). Use the env var to switch: it keeps the build cache, so a switch takes about 2 s. Editing `custom_program` changes the config checksum and causes one full rebuild (about 15 s). New programs need only a folder with a `main.cpp`. Shared code goes in `src/common/`. The sim self-test expects `blink`. Mbed Studio builds every `.cpp`, so there only one program folder can be in the project.
- `platformio.ini` puts the shared settings in `[env]`. `[env:nucleo_f401re]` (the default, via `default_envs`) adds the Renode debug config, and `[env:nucleo_f401re_board]` debugs the real board over ST-Link and builds into `.pio/build/nucleo_f401re_board/`. `flash.sh` and the `sim/` scripts use the default env's output. Keep `default_envs`: without it `pio run` builds both envs, and `pio run -t upload` uploads twice.
- `platform = ststm32 @ 20.1.0` is pinned (it brings GCC 9.2.1, `toolchain-gccarmnoneeabi @ 1.90201.191206`), so every machine gets the same toolchain.
- `platformio.ini` pins `platform_packages = platformio/framework-mbed @ 6.51506.231105`. In PlatformIO's version scheme that is Mbed OS **5.15.6**. Without the pin, the build silently uses Mbed OS 6. The build log must show `framework-mbed @ 6.51506.231105 (5.15.6)`.
- `-D PIO_FRAMEWORK_MBED_RTOS_PRESENT` gives the full RTOS build, matching Mbed Studio. Without it, PlatformIO builds bare-metal.
- `scripts/py3_compat.py` (`extra_scripts = pre:`) injects stand-ins for `imp` and `distutils.version.LooseVersion`/`distutils.spawn` into `sys.modules`. The Mbed OS 5 build tools import both, and PlatformIO's Python 3.13 no longer has them.
- `.mbedignore` (patterns written as `mbed-os/...`) excludes networking, BLE, storage, TLS and similar features. PlatformIO's 5.15.6 package is missing a nanostack header, so building those fails. Using one of them means removing its line and fixing that build.
- Debugging targets the **simulator**: `debug_tool = custom`, and `debug_server` launches Renode with `sim/debug.resc` (GDB on :3333, Renode monitor on :1234). `debug_init_cmds` mirror PlatformIO's built-in Renode config. For real hardware, use `-e nucleo_f401re_board` instead; it was verified on the board on 2026-12-10. `pio debug` rebuilds with `build_type = debug` into the same `.pio/build/nucleo_f401re/` directory.

### Simulator (`firmware/sim/`)
- `nucleo_f401re.repl`: Renode has no F401 model, so this reuses `platforms/cpus/stm32f4.repl` (F407) and adds LD2 on PA5, B1 on PC13 (inverted), and 84 MHz SysTick/TIM5. Without the 84 MHz override, Mbed's microsecond ticker runs about 8x slow. Peripherals beyond GPIO, timers and UART may not match a real F401.
- `machine.resc` is the shared setup: create the machine, load the `.repl`, `LoadELF $elf` in a `reset` macro. `$elf ?=` defaults to the PlatformIO build output, and callers may set it first. `blinky.resc` (interactive), `debug.resc` (GDB server, CPU halted until GDB continues) and `board_view.py` all include it.
- `board_view.py` (standard library only) starts Renode with `--disable-gui --port <free>` or attaches to one with `--attach [1234]`. It talks only through the monitor's telnet protocol: it polls `sysbus.gpioPortA.UserLED State` and `machine ElapsedVirtualTime`, sends `sysbus.gpioPortC.UserButton Press/Release` and `machine Reset`, and exposes USART2 through `emulation CreateServerSocketTerminal`. Renode's log goes to `.pio/board_view_renode.log`.
- Renode 1.17.1 is installed at `~/.local/opt/renode`, with `renode` symlinked in `~/.local/bin`. The first run downloads an STM32F40x SVD, which is cached in `~/.config/renode`. WARNING lines about `rcc`, `flash_controller` and `nvic` are expected.
- Testing debug from a non-interactive shell: `pio debug --interface=gdb` needs a TTY (it fails with `PermissionError` on stdin). Instead, start `renode --disable-gui --plain --port 1234 sim/debug.resc` and run `~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-gdb -batch -x <script> .pio/build/nucleo_f401re/firmware.elf` with `target extended-remote localhost:3333` / `load` / `tbreak main` / `monitor start` / `continue`. GDB 8.3 hits an internal assertion on `kill`/`detach` at the end of a batch session; that's harmless. For the board env, give `pio debug` a fake TTY instead: `script -qec "pio debug -e nucleo_f401re_board --interface=gdb -- -batch -x .pioinit -x <script>" /dev/null`, where the script holds `continue` / `next` / `print led` / `monitor reset run` / `detach` / `quit`.

## Mobile app

### Hard constraint: stay within the course scope
`docs/slides.md` lists the Kotlin and Android features the course taught. Use only those, so the student can explain every line at the exam. Before adding a library, API or pattern, check that it's in the "Allowed toolset" section. If it isn't (for example Room, Flow/StateFlow, Hilt, Ktor, WorkManager), propose it to the user and wait for approval. Prefer the course's patterns:
- View Binding, RecyclerView + Adapter/ViewHolder
- Intents, Fragments + Navigation/Safe Args
- ViewModel + LiveData, `viewModelScope.launch` coroutines
- Retrofit + Moshi, Coil
- JUnit 4 unit tests

The course never shows Android BLE code; it covers only BLE/GATT theory. The app still needs that code for the board link, so keep it minimal and follow "Phone ↔ board link" above.

**Open decision on the UI toolkit:** the course uses XML layouts + Views only, but `mobile/` is currently a Jetpack Compose template. The user hasn't chosen between migrating to XML Views and keeping Compose for the UI. Ask which toolkit to use before building new screens, and don't migrate on your own. The trade-offs are in `docs/slides.md`.

The practicals use old Groovy `build.gradle` files with `kotlin-android`/`kapt`. Translate their dependencies into `gradle/libs.versions.toml` + `build.gradle.kts`; don't copy them verbatim.

### Build
Build in Android Studio, or with Gradle from `mobile/`. There's no system `java`, so set `JAVA_HOME=/usr/local/android-studio/jbr` (bundled JDK 25, which matches `gradle-daemon-jvm.properties`). Also set `ANDROID_HOME=$HOME/Android/Sdk`: `local.properties` points at `/root/Android/Sdk`, and with `ANDROID_HOME` set the build works without editing it (verified).
```sh
./gradlew assembleDebug
./gradlew test                                                      # unit tests
./gradlew test --tests "com.example.iot_project.ExampleUnitTest"    # single test class
./gradlew connectedAndroidTest                                      # instrumented (device/emulator)
```
- SDK: a user-owned SDK lives at `~/Android/Sdk` (platform 37, build-tools 36, platform-tools). Android Studio was once run as root. That rewrote `local.properties` to `sdk.dir=/root/Android/Sdk` and left root-owned, mode-777 files behind; ownership and modes were fixed on 2026-12-10. **Never run it with sudo.** Launch it as the user with `studio` (symlink in `~/.local/bin`) or from the app menu (`~/.local/share/applications/android-studio.desktop`). The install in `/usr/local/android-studio` is user-owned, so updates work without root. If a command-line build can't find the SDK, check `local.properties`.
- AGP 9 with built-in Kotlin, so there's no `kotlin-android` plugin. minSdk 24, compile/target SDK 37. Versions live in `gradle/libs.versions.toml`.
- `gradle.properties` turns on the build cache (the main speedup: a clean build takes about 3 s instead of about 10 s), configuration cache, parallel execution, and larger Gradle/Kotlin daemon heaps.
