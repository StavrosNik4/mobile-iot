# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Repository

A university mobile IoT project with two independent parts:

- `firmware/`: C++ firmware for the **NUCLEO-F401RE** board, built with PlatformIO. The main target is **Mbed OS 6**: one separate PlatformIO project per idea (`firmware/ble/`, `firmware/ble_rgb/`, `firmware/motion/`; `motion` also has a Python/OpenGL PC viewer in `firmware/motion/viewer/`). An **Mbed OS 5** project (`firmware/src/`, runnable in the Renode simulator) is kept as a fallback.
- `mobile/`: Android app (Kotlin, Gradle Kotlin DSL, package `com.example.iot_project`). It's **still the untouched Jetpack Compose template**: no app code yet.

The course exam needs an Android app and a firmware that **interact**, and you must be able to explain both.

**Project decisions (2026-12-11, updated 2026-12-16):**
- **The professor's answer (2026-12-16): there are no minimum requirements for the firmware or the app.** What counts is the **communication between the two**, used to make something. So judge ideas by how clearly the phone ↔ board interaction works, not by how many sensors or features they have.
- **The team's own baseline: one sensor + one actuator**, linked to the app over BLE. Build up from there by trial and error in the lab. Don't plan for many features up front.
- **Sensors:** all the lab's Elegoo kit modules are available (`docs/sensors.md`). There's no need to use many, or the most advanced ones: prefer simple, reliable modules.
- **Sample code from the course** (both in the repo root):
  - `BLE_GattServer_CharacteristicUpdates/`: the firmware BLE example (Mbed OS 6.16). **Git-ignored** (1.5 GB).
  - **`ble-starter-android/ble-starter-android-master/`**: the Android BLE example, Punch Through's "Android BLE Starter App", which the professor gave out (see "Mobile app → Course BLE starter"). **Git-ignored (local only) since 2026-12-20**: it was tracked 2026-12-18…20, then removed from the repo because its review is saved in `docs/android-ble.md` (it's still in the git history of those commits). Teammates who need it can get it from the course page. It's **third-party reference code**: don't edit it in place, copy what we need into `mobile/`.
  - The user can download more from the course page: ask for them when they would help, instead of guessing.
- **Test phone:** no specific Android version. Keep the app's current minSdk 24 / target 37.

**Course-reference comments are on demand only (the user's rule, 2026-12-18).** Comments that link code to the course for the exam (for example `// [L4 p.16] notification …`, `// [P15] ViewModel + LiveData`) are added **only when the user runs the project skill `/course-comments <files>`** (`.claude/skills/course-comments/`). Don't add them otherwise, and don't commit them for the user: they decide when the comments go in. The skill holds the rules (tags, untaught topics skipped, comments only) and **`references.md`, a table of course pages verified in the PDFs**; add newly checked pages there. (A first sample on `motion` was made and reverted; the user wanted it on demand.)

`docs/` (git-tracked) holds the project's own notes:
- `slides.md`: what the course slides teach for the mobile side, i.e. the allowed toolset (see "Mobile app" below).
- `sensors.md`: the lab sensors on the Nucleo (see `guides/` below).
- `android-ble.md`: **review of the course's Android BLE starter** (`ble-starter-android/`) and **our app plan**: what to reuse, how its queue/permissions/notifications work, gotchas, and the Gradle/licence notes. **Read it before writing any app BLE code.**
- `notes.md`: the team's free-form scratch notes. Don't restructure it unless asked.

`photos_screenshots/` (git-ignored, about 20 MB) holds lab photos of the equipment, with a `README.md` describing each one: the Nucleo + X-NUCLEO-IDB05A1 (it has Arduino **sockets on top**), the breadboard setup (HC-SR04, buzzer module, bare RGB LED with one resistor per colour, `ble_rgb` running purple), and an **Adafruit FLORA LSM9DS0** 9-axis sensor. To look at a photo, make a small copy first, because they're 12 MP: `pymupdf.open(path)[0].get_pixmap(matrix=pymupdf.Matrix(0.25, 0.25))` applies the EXIF rotation.

`slides/` (git-ignored) holds the course PDFs: lectures `1`–`5` and `Practical class 01`–`16`. The local copies have had their password removed. If a fresh download from the course site is locked, ask the user for the password, which is not stored in the repo. To read them, use pymupdf from the git-ignored `.venv`: `.venv/bin/python -I`, then `doc = pymupdf.open(path); page.get_text()`. Some pages are images only; render them with `page.get_pixmap(dpi=60).save(...)` and look at the result. `docs/slides.md` (git-tracked) is the summary of what the course teaches for the mobile side.

`guides/` (also git-ignored, so local only) holds the lab's Elegoo sensor-kit PDFs, which are written for an Arduino UNO. **`docs/sensors.md`** (git-tracked) translates them to the NUCLEO-F401RE. It covers the Elegoo modules plus the **Adafruit FLORA LSM9DS0** (I2C 9-axis: accelerometer/magnetometer at `0x1D`, gyroscope at `0x6B`, 3.3 V only, sew-on pads). It has a pin/PWM-timer table, the pins the BLE shield takes, 3.3 V rules, code for each module, and (section 8) the **resistor colour code and LED resistor values at 3.3 V**. Read it before wiring a sensor or writing sensor code, and mark a sensor "✓ tested on board" there once it works on the real board. Its snippets were compiled for **Mbed OS 5**. In an OS 6 project, port them as described under "Firmware → Mbed OS 6 gotchas".

## Status and next steps (agreed direction, 2026-12-17)

**Where we are:**
- BLE works in both directions (`ble`, `ble_rgb`, tested with nRF Connect).
- The **motion controller** (`firmware/motion`, LSM9DS0) works on the board, and the user tested the 3D viewer: "works pretty well". Whether that included a hand test of the compass calibration and the yaw return-to-zero wasn't confirmed, so ask before marking them ✓.
- The Android app hasn't been started.

**The proposed project (to confirm with the team):** the motion controller drives a **tilt game on the phone**, a 2D top-view version of the viewer's plate-and-ball. The board gives **feedback** (RGB LED colour or buzzer) when you score. So BLE carries data **both ways**: board → phone = orientation, phone → board = commands + feedback. That also covers the team's one-sensor + one-actuator baseline.

**Next steps, in order:**
1. **Firmware `firmware/motion_ble/`: built 2026-12-20 (builds with 0 warnings in `src/`), NOT yet tested on the board** (the user is away from the lab). Next: wire it up and run `TESTING.txt` section D / its README's nRF Connect steps. The GATT table is under "BLE programs" below.
   - **The game feedback design (the user's choice, 2026-12-20):** the app writes **1-byte event codes**, and the board plays the light + sound by itself (`feedback.*`). **The countdown** = the app writes `04` once per second during the last 3 s of a target's timer.
   - **Buzzer:** both types are supported through `BUZZER_PASSIVE` in `feedback.h` (passive = notes; active = beep rhythms). The lab's sealed Elegoo module is probably active.
   - **Pins:** shield D3/D7/D11/D12/A0/A1, LSM9DS0 D14/D15, RGB D9 (R)/D6 (G)/D5 (B) like `ble_rgb`'s code, buzzer D10 (TIM4, separate from the LED timers).
   - **Design:** everything runs on one `EventQueue` (sensor tick `call_every(10ms)`, BLE events, feedback steps `call_in`). The calibrations are non-blocking state machines in the tick. The scan response carries the service UUID. On connect it asks for a 15–30 ms connection interval (25 notifications/s). Without the sensor, BLE + feedback still work.
   - `lsm9ds0.*` / `orientation.*` are **copies** of `motion/src/`: keep them in sync.
2. **App:**
   - **(a)** ✓ `ble-starter-android/` reviewed (`docs/android-ble.md`). Next: test the starter on the lab phone against `firmware/ble`, and have the user settle **XML vs Compose** (the starter uses XML + View Binding, like the course).
   - **(b)** First version: scan → connect to `IoT-Motion` → live pitch/roll/yaw + buttons for the commands.
   - **(c)** The game screen (tilt → ball), sending the feedback event codes (point, life lost, game over, countdown ticks, start).
   - **The full app plan** (XML + View Binding, OpenGL ES 1.x game, Room leaderboard, BLE with a phone-sensor fallback) was approved in plan mode and saved at `~/.claude/plans/curious-booping-dream-of-b26b7d0a-0720-4811-b61a-34972a40dede.md` (local only). **The game rules** = the Python viewer's `PlateScene` (countdown per target, 3 lives, the target shrinks, game over), tested on the laptop 2026-12-20.
3. **Team handover:** the user is away on Friday. They were offered a short `docs/handover.md` (status, how to run things, these next steps); write it if they ask.

## Phone ↔ board link: Bluetooth Low Energy

The link will be **BLE** (decided 2026-12-10). Lecture 4, "Communication Protocols", pages 10–18, covers it, but only the theory.

**Hardware and library (decided 2026-12-11):** the lab uses ST's **X-NUCLEO-IDB05A1** shield (BlueNRG-MS) on top of the Nucleo. Its driver is Mbed OS 6's `COMPONENT_BlueNRG_MS`, which **Mbed OS 5.15 doesn't have**. The lab's example `BLE_GattServer_CharacteristicUpdates/` (repo root, git-ignored, 1.5 GB because it bundles its own copy of Mbed OS) uses **Mbed OS 6.16**. The shield takes **D3 (SPI SCK), D7 (reset), D11 (MOSI), D12 (MISO), A0 (IRQ) and A1 (CS)**. D13/LD2 stays free. The Android-side sample is `ble-starter-android/` (see "Mobile app").

**BLE programs (Mbed OS 6, each a separate PlatformIO project; run with `./flash.sh <name> -m`).** These are **test tables**, not yet the final protocol. Custom UUIDs share the base `xxxxxxxx-74c5-4dc0-aeb0-3b8180d4be95`, with the first 4 bytes `0000a00N` for `ble` and `0000b00N` for `ble_rgb`; use a new prefix for new services. Every characteristic has a User Description (`0x2901`) with its name. Write authorization rejects malformed writes, so nRF Connect shows an error.

| Program | Device name | Characteristic | UUID | Properties | Format |
|---|---|---|---|---|---|
| `ble` ✓ tested with nRF Connect 2026-12-11 | `IoT-Nucleo` | (service) | `0000a000-…` | | |
| | | LED | `0000a001-…` | read, write (only `00`/`01`) | uint8, 1 = LD2 on |
| | | Button | `0000a002-…` | read, notify | uint8, 1 = B1 pressed |
| | | Temperature | `0x2A6E` (SIG) | read, notify, every 1 s | int16 LE, hundredths of °C (chip `ADC_TEMP`) |
| `ble_rgb` works over BLE (2026-12-11) | `IoT-RGB` | (service) | `0000b000-…` | | |
| | | Color | `0000b001-…` | read, write (exactly 3 bytes) | R, G, B bytes 0–255 → PWM on **R=D5, G=D6, B=D9** |
| **`motion_ble`** builds, not yet tested (2026-12-20) | `IoT-Motion` | (service, also in the **scan response**) | `0000c000-…` | | |
| | | Orientation | `0000c001-…` | read, notify (~25/s) | pitch, roll, yaw: 3 × **int16 LE**, hundredths of a degree |
| | | Command | `0000c002-…` | write (exactly 1 byte) | `01` yaw → 0, `02` gyro re-calibration + yaw 0, `03` compass calibration (15 s) |
| | | Feedback | `0000c003-…` | write (exactly 1 byte) | game event → LED + buzzer pattern: `00` stop, `01` point, `02` life lost, `03` game over, `04` countdown beep, `05` game start |

- `ble_rgb` details:
  - At startup it runs a **red → green → blue self-test**, then shows the default colour **purple `800080`** (`DEFAULT_COLOR`).
  - PWM runs at 1 kHz.
  - `COMMON_ANODE` inverts the outputs for common-anode modules.
  - In the lab the first wiring had R and B swapped. The user chose to **swap wires, not code**, so keep the pins as documented.
- The step-by-step nRF Connect tests are in each program's README and in `firmware/TESTING.txt` section C. The hex/byte-order rules for reading values are in `firmware/ble/README.md` ("Reading the values").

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
- **BLE code lives in separate PlatformIO projects on Mbed OS 6.17** (`firmware/ble/`, `firmware/ble_rgb/`; each has `platformio.ini` + `mbed_app.json` + `src/main.cpp` + `README.md`; to add one, see "One project folder per idea" below) (`framework-mbed @ 6.61700.231105`, the closest to the lab's 6.16 that PlatformIO offers). It's the main (Mbed OS 6) project, and OS 6 APIs (chrono literals, `BUTTON1` instead of `USER_BUTTON`, `ble::GattServer::EventHandler`) are fine there. It's separate because PlatformIO reads one `mbed_app.json`/`.mbedignore` per project (`$PROJECT_DIR`), and BLE needs `mbed_app.json` (`components_add: BlueNRG_MS`, `features_add: BLE`, `extra_labels_add: CORDIO`). The OS 6 build needs no `.mbedignore`; a full build takes about 85 s, and later builds take seconds. It reuses `../scripts/py3_compat.py`.
- **Mbed OS 6 is the main target (decided 2026-12-11).** The final firmware (BLE + sensors in one program) is built on **Mbed OS 6**, like the course's BLE example. The OS 5 project (`firmware/` + `src/blink`, `src/ultrasonic`) stays as a **fallback**, so the user can go back if the course turns out to require OS 5. Don't delete or break it. Sensor code moved into OS 6 needs small ports (`Serial` → `printf`, `USER_BUTTON` → `BUTTON1`, and no `%f` in the default minimal printf).
- The OS 5 project's `.mbedignore` still excludes `mbed-os/features/FEATURE_BLE/*` and `nanostack`, and that's fine: OS 5 doesn't do BLE here.
- **Renode can't simulate the BLE shield.** BLE code is tested only on the real board, using `./flash.sh ble` (`--sim` is refused). Keep the sensor and actuator logic separate from the BLE code so it can still run in the simulator.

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
- **Decoding the test GATT table's values in Kotlin.** `BluetoothGattCharacteristic.value` / `onCharacteristicChanged` give a `ByteArray`. Kotlin `Byte` is **signed** (−128…127):
  - LED / Button (uint8): `val v = bytes[0].toInt() and 0xFF` (`and 0xFF` turns the signed byte into 0–255). Write the LED with `byteArrayOf(1)` / `byteArrayOf(0)`.
  - Temperature (int16 **little-endian**, so the first byte is the low byte): `val raw = (bytes[1].toInt() shl 8) or (bytes[0].toInt() and 0xFF)`, then `val celsius = raw / 100.0`. The high byte keeps its sign, so negative temperatures also come out right. **Don't** read the bytes in display order: nRF Connect shows `BF 08`, which is `0x08BF` = 2239 → 22.39 °C. Reading it as `0xBF08` gives 489 °C.
  - Put this conversion in a small function and unit-test it with JUnit (a course topic): `BF 08` → 22.39, `5E 08` → 21.42, `FF FF` → −0.01.

## Firmware

### Mbed OS versions: 6 is the main target, 5 is kept as a fallback
Decided 2026-12-11. The BLE shield's driver and the course's BLE example need **Mbed OS 6**, so new firmware work (the final BLE + sensor program) goes into an **OS 6 project** (currently `firmware/ble/`, `firmware/ble_rgb/`, `firmware/motion/` and `firmware/motion_ble/`, Mbed OS 6.17). Mbed Studio is unreliable on Linux, so both projects use **PlatformIO**.

**One project folder per idea (the user's rule, 2026-12-16).** Each new project idea gets its **own folder**, `firmware/<idea>/`, like `ble/` and `ble_rgb/`. Never put a new idea into an existing project. Earlier projects stay as working references.
- **Create one** by copying `ble_rgb/platformio.ini` and `ble_rgb/mbed_app.json` (change the comment at the top), then add `src/main.cpp` and a `README.md` (wiring, GATT table, nRF Connect test steps). `./flash.sh <idea>` and `./flash.sh -l` pick it up automatically. The first build of a new folder is a full Mbed OS 6 build (about 90 s).
- **Use a fresh UUID prefix** for its service (`0000c00N-…`, `0000d00N-…` on the shared base) and its own device name (`IoT-<Idea>`), so several boards and nRF Connect never mix them up.
- **Split the C++ into several files only when it's needed**, i.e. when an idea has enough components that one `main.cpp` gets hard to follow. Then give each component its own `src/<component>.h` + `src/<component>.cpp` (for example `rgb_led.*`, `sonar.*`, `ble_service.*`), with `main.cpp` wiring them together. PlatformIO compiles every `.cpp` in `src/` automatically, so no config change is needed. Small ideas stay in a single `main.cpp`, like `ble` and `ble_rgb`. `motion` is the split example: `lsm9ds0.*` (driver), `orientation.*` (maths), `main.cpp`.

**Ideas so far:**
- `ble`, `ble_rgb`: the BLE tests (tables above).
- **`motion`** (2026-12-16, updated 2026-12-17): a handheld motion controller (teammate's idea: tilt/rotation → app animation, game or art). No BLE in it; the BLE version is **`motion_ble`** (`IoT-Motion`, `0000c00N-…`, below).
  - **Firmware:**
    - **Sensor:** the Adafruit FLORA **LSM9DS0** on I2C (D14/D15, 3V3), ranges **±4 g, ±2000 °/s** (`CTRL_REG4_G` = `0xA0`), **±4 gauss**.
    - **Timing:** loop at 100 Hz on fixed ticks (`ThisThread::sleep_until` + `Kernel::Clock`, resynced only when > 50 ms late). It prints the human-readable line **25/s** at **115200 baud** (unlike the others' 9600). Measured: exactly 25.0 lines/s. Plain `sleep_for` gave 18/s, because printing a line takes about 13 ms.
  - **`orientation.cpp`:**
    - **Tilt-corrected gyro rates** (Euler-angle rate equations), not one gyro axis per angle.
    - **Pitch/roll:** complementary filter (0.98 gyro, written with `wrap180` so 180→−180 roll isn't averaged to 0).
    - **Yaw:** gyro, plus after the compass calibration a 0.01/step pull towards the compass yaw, skipped while |field| is off by more than ±25 %.
    - **Compass calibration:** per-axis min/max → hard-iron offset + diagonal soft-iron scale. Refused if any axis range is < 300 mG.
    - **Signs:** the per-gyro-axis `GYRO_*_SIGN` are +1 (confirmed on the board). `HEADING_TO_YAW_SIGN` = **+1**: re-analysing the first log with its offset removed, heading and yaw turned the same way 25:6. The uncalibrated log had suggested −1, which was wrong.
  - **Button B1:** short (< 1 s) = gyro bias + zero yaw. Hold ≥ 2 s (LD2 lights to say "release") = 15 s compass calibration. It's **runtime only** (lost at reset, by the user's choice).
  - **Verified (2026-12-17):**
    - On the board: WHO_AM_I OK, 25.0 lines/s, pitch/roll good.
    - **Host simulation of the maths** (compile `orientation.cpp` with a stub `mbed.h` and feed synthetic ZYX motion): old yaw 85° off vs new 1°, 1 °/s gyro bias over 30 s: 27° without the compass vs 0.1° with it, and the calibration recovers the offsets to 1 mG.
    - **By the user (2026-12-17):** the viewer, live with the board, "works pretty well". Whether the compass calibration and the yaw return-to-zero were tried by hand (README movement checklist steps 7–8) isn't confirmed yet.
  - **Viewer: `firmware/motion/viewer/`** (Python, pygame + PyOpenGL fixed pipeline, its own `.venv` from `requirements.txt`).
    - Parses the firmware's exact data line (`data_source.py`, keep in sync with `print_line()` in `main.cpp`). Unparsable lines containing `|` are half lines and are ignored; other non-data lines are shown as the board status.
    - Two scenes (`scenes.py`): the object copies the orientation; the plate + ball is a game. Device → GL axes: X→−Z, Y→−X, Z→+Y, rotations yaw→pitch→roll, and `--flip` reverses axes.
    - Sources: serial (auto `/dev/ttyACM*`), `--replay FILE --rate N` (`samples/output_2026-12-17.txt` is the 10/s first-test log), `--keyboard`.
    - **Headless testing:** `--selftest` (parse only; 106/106) and `--screenshot PNG --frames N` (the shot is taken **before** the buffer swap; after `flip()` it would read a stale frame). Look at the PNG with the Read tool. Verified with the replay, the keyboard and **live from the board** (25.0 lines/s).
    - Only one program can open the serial port at a time.
- **`motion_ble`** (2026-12-20): the game controller = `motion` + BLE (`IoT-Motion`) + game feedback (RGB LED + buzzer). Split into `lsm9ds0.*` + `orientation.*` (copied from `motion`), `feedback.*` (event → light/sound pattern player) and `main.cpp` (GATT, BLE events, sensor tick). It still prints `motion`'s data line (10/s, 115200 baud), so the viewer works with it. Details: the status section above, the GATT table, `firmware/motion_ble/README.md`.

The **OS 5 project** (`firmware/platformio.ini` + `src/<program>/`, Mbed OS 5.15.6) stays **working and untouched**, so the user can switch back if the course requires OS 5. Code in it must keep using OS 5 APIs: `thread_sleep_for(ms)`, `wait_ms()`, `ThisThread::sleep_for(uint32_t ms)`, `Serial`, `USER_BUTTON`. Don't use OS 6 APIs there: no chrono literals (`500ms`), no `ThisThread::sleep_for(chrono)`, no `BufferedSerial`. In OS 6 projects those OS 6 APIs are fine.

**Mbed OS 6 gotchas** (all hit or checked while building `ble`/`ble_rgb`):
- **`printf` has no `%f`.** The default `target.printf_lib` is `minimal-printf` with floating point off, so print fixed-point numbers as integers (`"%d.%02d"`). The OS 5 project's `printf` does support floats.
- **Renamed or removed APIs:** the user button is **`BUTTON1`** (`USER_BUTTON` no longer exists). `Serial` was removed: use `printf`, whose baud rate is set by `platform.stdio-baud-rate` in `mbed_app.json`, kept at 9600 to match `monitor_speed`.
- **Pin names and PWM timers** (D5 TIM3_CH1, D6 TIM2_CH3, D9 TIM3_CH2, …) match the table in `docs/sensors.md`. `ADC_TEMP` exists in OS 6 too.
- **Two Mbed packages side by side:** PlatformIO keeps OS 6.17 in `~/.platformio/packages/framework-mbed/` and OS 5.15.6 in `framework-mbed@6.51506.231105/`. When checking an API, look in the right one.
- **Ignore framework warnings:** an OS 6 build prints hundreds of them (cellular, Cordio, …). To check our own code, grep the build log for `src/` (all our files, also when a project is split into several `.cpp` files).

`pio` must resolve to `~/.local/bin/pio`, a symlink to `~/.platformio/penv/bin/pio` (PlatformIO 6.2). `/usr/bin/pio` is a broken apt package (PlatformIO 4.3.4) that crashes with `AttributeError: ... resultcallback`. If a shell hits it, run `hash -r` or call `~/.platformio/penv/bin/pio` directly. No virtualenv is needed.

### Commands (run from `firmware/`)
```sh
pio run                                   # build -> .pio/build/nucleo_f401re/firmware.{elf,bin}
pio run -t clean
./flash.sh [PROGRAM] [-m|--sim|-l]        # build + flash src/PROGRAM/ or the separate project PROGRAM/ (ST-Link, else copy .bin to NODE_F401RE drive); -m monitor, --sim Renode, -l list
./flash.sh ble -m                         # BLE test (LED/button/temperature), separate Mbed OS 6 project in ble/
./flash.sh ble_rgb -m                     # BLE → external RGB LED (D5/D6/D9)
pio run -d ble_rgb                        # build an OS 6 project with plain pio (-t upload to flash)
pio device monitor -d ble_rgb             # serial console of an already-flashed OS 6 program
./flash.sh motion -m                      # motion controller (LSM9DS0), 115200 baud
./flash.sh motion_ble -m                  # game controller: motion over BLE + LED/buzzer feedback, 115200 baud
pio run -d motion -t nobuild -t upload    # re-flash the last build without compiling
# PC viewer for motion (close any serial monitor first; one-time: python3 -m venv .venv && .venv/bin/pip install -r requirements.txt)
cd motion/viewer && .venv/bin/python viewer.py            # live from /dev/ttyACM*
.venv/bin/python viewer.py --replay samples/output_2026-12-17.txt --rate 10   # no board
.venv/bin/python viewer.py --selftest                     # headless: parse the sample log
PROGRAM=ultrasonic pio run                # build one program with plain pio
pio run -t upload                         # flash over ST-Link only (needs the board)
pio device monitor                        # serial console, 9600 baud
renode sim/blinky.resc                    # run firmware.elf in Renode (GUI monitor + USART2 window)
python3 sim/board_view.py                 # run in Renode with a live tkinter drawing of the board
python3 sim/board_view.py --selftest 3    # headless check: prints LED changes, exit 0 if it blinks
pio debug --interface=gdb                 # GDB against Renode (VS Code: Run and Debug > "PIO Debug")
pio debug -e nucleo_f401re_board --interface=gdb   # GDB on the real board over ST-Link
```
There are no unit tests. Verify in this order:
- **OS 5 programs:** a successful build, then the headless simulator check (`--selftest`, or `renode --disable-gui --console --plain -e "include @sim/blinky.resc; pause; emulation RunFor \"00:00:03\"; quit"`), then the real board. Blinky should give LED changes about 500 ms apart in simulated time.
- **OS 6 / BLE programs:** a successful build, then the board. There's no simulator, because Renode can't model the shield. The phone part (nRF Connect) is done by the user.

`firmware/TESTING.txt` is the user-facing manual test checklist (A: no board, B: board, C: BLE with nRF Connect); keep it in sync when the workflow changes.

**Checking the board from a non-interactive shell:**
- Read the serial port with pyserial from PlatformIO's Python (`~/.platformio/penv/bin/python`, `serial.Serial('/dev/ttyACM0', 9600)`). Plain `cat /dev/ttyACM0` is unreliable, and stale lines can stay buffered after a re-flash.
- Use the program's baud rate (9600, but `motion` uses 115200). To capture start-up messages, open the port first, then reset the board without re-flashing: `~/.platformio/packages/tool-openocd/bin/openocd -s ~/.platformio/packages/tool-openocd/openocd/scripts -f interface/stlink.cfg -f target/stm32f4x.cfg -c "init; reset run; shutdown"`.
- **Before flashing, check what's wired.** A program that drives pins the user has wired differently (for example the BLE shield's D3 vs the ultrasonic Echo on D3) can damage hardware. Reading the current serial output first shows what's running.

### Build configuration (non-obvious, don't "clean up")
- **Programs:** `flash.sh` also accepts **separate projects**, i.e. any `firmware/<name>/platformio.ini` (`ble`, `ble_rgb`), and passes `-d <name>` to pio. It refuses `--sim` for them, and `-l` labels each one Mbed OS 5 or 6. The same name in both places is an error. Each `src/<name>/main.cpp` is a separate program (`blink`, `ultrasonic`). `scripts/select_program.py` (pre-script) sets `SRC_FILTER` to `+<name/> +<common/>`. The name comes from the `PROGRAM` env var, or else `custom_program` in `[env]` (default `blink`). Use the env var to switch: it keeps the build cache, so a switch takes about 2 s. Editing `custom_program` changes the config checksum and causes one full rebuild (about 15 s). New programs need only a folder with a `main.cpp`. Shared code goes in `src/common/`. The sim self-test expects `blink`. Mbed Studio builds every `.cpp`, so there only one program folder can be in the project.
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

**Open decision on the UI toolkit:** the course uses XML layouts + Views only, but `mobile/` is currently a Jetpack Compose template. The course's Android BLE starter also uses XML + View Binding, which points towards migrating to XML. The user hasn't chosen yet. Ask which toolkit to use before building new screens, and don't migrate on your own. The trade-offs are in `docs/slides.md`.

### Course BLE starter (`ble-starter-android/ble-starter-android-master/`)
**Reviewed 2026-12-17 → `docs/android-ble.md`** (full notes and the app plan). The essentials:
- **What it is:** Punch Through's "Android BLE Starter App", **Apache 2.0**.
  - XML + **View Binding**, `RecyclerView` adapters, explicit Intents.
  - `MainActivity` (scan) → `BleOperationsActivity` (a generic read/write/notify playground).
  - **`ble/ConnectionManager`** is a singleton with a **one-at-a-time GATT operation queue**: each callback calls `signalEndOfOperation()`, and notifications bypass the queue. It also handles CCCD writes for notifications, an automatic MTU 517 request, and the API 33 write overloads through `executeWrite()`.
  - `PermissionsHelper` + the manifest give the complete Bluetooth permission set (API ≤ 30 legacy + location; 31+ SCAN/CONNECT).
- **Plan:** reuse the `ble/` package, `PermissionsHelper` and the scan flow (replace Timber with `Log`; keep the licence headers and note our changes). Write our own ViewModel + LiveData (`postValue`, because callbacks come on a binder thread) and our own screens.
- **Pitfalls:**
  - Listeners are held by `WeakReference`, so keep a strong reference to yours.
  - There's no per-operation timeout.
  - **The starter scans without a filter, and our firmware only advertises its name.** `motion_ble` now puts the service UUID in its **scan response**, so filter by UUID (`ScanFilter.setServiceUuid`); the older test programs need a name filter.
- **Before writing app code:** test the starter itself on the lab phone against `firmware/ble`. It builds from its own folder with its own Gradle wrapper (AGP 8.3, JDK 17); **never copy its Groovy Gradle files** into `mobile/`.
- **Not in git (since 2026-12-20):** `ble-starter-android/` is in `.gitignore`; the local copy stays for reference. When we copy its files into `mobile/`:
  - **Licence:** keep the Apache 2.0 header in each copied file and credit Punch Through in `mobile/README.md`.
  - **Permissions:** the downloaded files have mode 777. Copied files should be 644 (`chmod 644`), with only a `gradlew` executable.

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
