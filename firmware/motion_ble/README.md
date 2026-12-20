# Motion controller over BLE (`firmware/motion_ble/`)

The game controller for the app: the board measures its orientation with the **LSM9DS0** and sends it to the phone over **BLE**. The phone sends back **commands** (calibrations) and **game feedback**, which the board plays on an **RGB LED** and a **buzzer**.

It combines [`motion/`](../motion/README.md) (sensor + angle maths, copied into `src/`) with the BLE patterns of [`ble/`](../ble/README.md) and [`ble_rgb/`](../ble_rgb/README.md). Mbed OS 6, a separate PlatformIO project.

**Status (2026-12-20): builds; not yet tested on the board.**

## GATT table

Device name **`IoT-Motion`**. The scan response carries the service UUID, so the app can filter its scan by UUID. All custom UUIDs use the base `xxxxxxxx-74c5-4dc0-aeb0-3b8180d4be95`.

| Characteristic | UUID | Properties | Format |
|---|---|---|---|
| (service) | `0000c000-…` | | |
| **Orientation** | `0000c001-…` | read, notify (~25/s) | 6 bytes: **pitch, roll, yaw** as 3 × **int16 little-endian**, hundredths of a degree (`D2 04` = 0x04D2 = 1234 = 12.34°) |
| **Command** | `0000c002-…` | write (exactly 1 byte) | `01` yaw → 0 · `02` gyro re-calibration (keep still 2 s) + yaw 0 · `03` compass calibration (turn in all directions for 15 s) |
| **Feedback** | `0000c003-…` | write (exactly 1 byte) | game event → light + sound, see the next table |

Every characteristic has a User Description (`0x2901`), so nRF Connect shows its name. Wrong writes (wrong length, unknown code) are rejected, and nRF Connect shows an error.

### Feedback events (`0000c003`)

| Byte | Event | Sound (passive buzzer) | Light |
|---|---|---|---|
| `00` | stop | silence | idle colour |
| `01` | **point** | quick rising "ding" (C6 → G6) | green flash |
| `02` | **life lost** | three falling notes (G4 E4 C4) | red |
| `03` | **game over** | slow falling melody (G4 F4 E4 D4 C4) | red blinking |
| `04` | **countdown** | one short beep (A5) | orange flash |
| `05` | **game start** | rising arpeggio (C5 E5 G5 C6) | blue → green |

- **The board plays each pattern by itself;** the app only sends one byte. A new event interrupts the one playing.
- **Countdown:** the app sends `04` once per second during the last 3 seconds of a target's timer (3 writes = "beep, beep, beep").
- **Idle colour:** dim blue while a phone is connected, off otherwise.
- **Start-up self-test:** red, green, blue, then one beep.
- The patterns are tables in `src/feedback.cpp` (`{note, ms, R, G, B}`), easy to change.

## Wiring

| Part | Pins | Notes |
|---|---|---|
| X-NUCLEO-IDB05A1 shield | D3, D7, D11, D12, A0, A1 | on top of the Nucleo |
| LSM9DS0 (FLORA) | 3V → **3V3**, GND, SDA → **D14**, SCL → **D15** | same as `motion/` (its README has the socket map) |
| RGB LED module | R → **D9**, G → **D6**, B → **D5**, `-` → GND | same as `ble_rgb` (common cathode; `COMMON_ANODE` in `feedback.cpp`) |
| Buzzer | S → **D10**, `+` → 3V3 (5V for louder), `-` → GND | D10 is on timer TIM4, separate from the LED pins' timers |

**Passive or active buzzer?** Set `BUZZER_PASSIVE` at the top of `src/feedback.h`:
- `1` = **passive** (plays real notes; the default).
- `0` = **active** (beeps at its own pitch; the patterns become rhythms). The lab's sealed Elegoo module is probably active.
- **Quick test:** connect its `S` to 3V3. If it beeps by itself, it's active. If an active module beeps when `S` is *low*, also set `BUZZER_ACTIVE_LOW` to `1`.

Without the sensor, BLE and the feedback still work (LD2 blinks fast and no orientation is sent), so the lights and sounds can be tested on their own.

## Run

```sh
cd firmware
./flash.sh motion_ble -m      # flash + serial console, 115200 baud
```
Expected, with the sensor lying still: the LED self-test, then
```
=== Motion controller over BLE (IoT-Motion) ===
Sensor OK (+-4 g, +-2000 deg/s, +-4 gauss)
Calibrating the gyroscope: keep the sensor STILL for 2 s...
BLE initialized
Advertising as "IoT-Motion" - scan for it in nRF Connect or the app
Gyro bias (x10, deg/s): ... - done
Running: orientation over BLE 25/s, data lines 10/s.
acc[mg] x= ... | pitch= ... roll= ... yaw= ... heading= ...
```
The data lines are the same as `motion/`, so the **Python viewer** also works with this firmware (close the console first): `cd motion/viewer && .venv/bin/python viewer.py`.

**Blue button B1:** the same as `motion/`. A short press = gyro re-calibration + yaw 0; hold 2 s = compass calibration.

## Test with nRF Connect (before the app)

1. Flash, open the console, and keep the sensor still for 2 s.
2. nRF Connect → SCANNER → find **IoT-Motion** → CONNECT. Console: `Connected`; the LED turns **dim blue**.
3. Open the service `0000c000-…`. It has 3 characteristics, with their names shown.
4. **Orientation:** tap the three-arrows icon (notifications ON). The value changes quickly while you tilt the sensor. Lying flat, pitch and roll are about `00 00`; tilt it and decode as described under "GATT table".
5. **Feedback:** on `…c003…` write (up-arrow) BYTE ARRAY `01` → a ding + green flash. Try `02`, `03`, `04`, `05`, and `00` to stop. `06` or `0102` → rejected.
6. **Command:** on `…c002…` write `01` → console `Yaw set to 0`. `02` → gyro calibration (keep still). `03` → compass calibration (turn it in all directions for 15 s).
7. **Connection speed:** the console should print `Connection interval now N x 1.25 ms`. For 25 notifications/s, N ≤ 32 (40 ms) is needed. If the phone keeps a longer interval, notifications are skipped (`Notify failed …`).
8. DISCONNECT → console `Disconnected`, the LED goes off, and the board advertises again.

## Files

| File | What |
|---|---|
| `src/main.cpp` | GATT table, BLE events, the 100 Hz sensor tick (on the event queue), non-blocking calibrations, the serial data line |
| `src/feedback.h/.cpp` | RGB LED + buzzer, event → pattern player (scheduled with `call_in`, never blocks) |
| `src/lsm9ds0.*`, `src/orientation.*` | **Copied from `motion/src/`**: keep the two copies in sync |

**Everything runs on one event queue** (main thread): BLE events, the sensor tick (`call_every(10ms)`) and the feedback steps. So the gyro (2 s) and compass (15 s) calibrations are small state machines inside the tick instead of blocking loops, and BLE keeps working while they run.
