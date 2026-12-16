# Motion-controller prototype (`firmware/motion/`)

**Idea:** a handheld controller that measures movement, tilt and rotation. Later the Android app turns these into an animation, a small game or an "artistic projection".

**This step:** firmware only. It reads the **Adafruit FLORA LSM9DS0** (accelerometer + gyroscope + magnetometer) and prints the raw values plus the computed angles on the serial console, so the team can judge whether the idea feels good. BLE and the app come next, if we keep it.

Mbed OS 6, a separate PlatformIO project like `ble/` and `ble_rgb/`. BLE is configured in `mbed_app.json` for later, but this program doesn't start it, so the BLE shield can stay on or come off.

## Wiring

The FLORA board has **6 sew-on pads and no pins** (photo: `photos_screenshots/IMG_1481.jpeg`). **Solder 4 short wires** to the pads for a reliable connection, or use crocodile clips for a first try.

| LSM9DS0 pad | Nucleo pin | With the BLE shield on |
|---|---|---|
| `3V` | **3V3** (**never 5V**) | **CN6** (8-socket power header), **4th** socket from the printed `1`. Not the 5th (5V)! |
| `GND` | **GND** | **CN5**, 7th socket (or CN6, 6th/7th) |
| `SDA` (either one) | **D14** | **CN5**, 9th socket |
| `SCL` (either one) | **D15** | **CN5**, 10th (last) socket |

```
CN5 (10 sockets):  1    2    3    4    5    6    7    8    9    10
                   D8   D9   D10  D11  D12  D13  GND  AREF SDA  SCL
CN6 (8 sockets):   1    2      3      4     5    6    7    8
                   NC   IOREF  RESET  3V3   5V   GND  GND  VIN
```
Each header has a small `1` printed at its first socket. The Nucleo also prints `SCL/D15` and `SDA/D14` next to the end of CN5.

**Before plugging USB in:** check that `3V` goes to **3V3, not 5V**. That's the only mistake that can damage the sensor; swapped SDA/SCL just gives `[no answer]`. Keep the sensor **flat and still** for the first 2 s after start-up (gyro calibration, green LED on).

- The two `SDA` and two `SCL` pads are the same signal. The second pair is for chaining more FLORA boards.
- D14/D15 don't clash with the BLE shield (D3, D7, D11, D12, A0, A1) or with `ble_rgb`'s LED pins (D5, D6, D9).
- Keep the sensor **away from the laptop, magnets and the USB cable** when you look at the compass heading.

## Run

```sh
cd firmware
./flash.sh motion -m          # flash + serial console at 115200 baud (Ctrl+C to exit)
```

Start-up, **with the sensor lying still**:
```
=== Motion controller prototype (LSM9DS0) ===
LSM9DS0 WHO_AM_I: XM=0x49 (want 0x49), G=0xD4 (want 0xD4)
Sensor OK (+-4 g, +-500 deg/s, +-4 gauss)
Calibrating the gyroscope: keep the sensor STILL for 2 s...     (green LED on)
Gyro bias (x10, deg/s): x=3 y=-5 z=1 - done
Running: 10 lines/s. Press the blue button (B1) to re-calibrate and set yaw to 0.
acc[mg] x=   -12 y=    31 z=  1003 | gyro[dps] x=   0.1 ... | pitch=   0.7 roll=   1.8 yaw=   0.0 heading= 143.2
```

**If you see `[no answer]` and the green LED blinks fast,** the sensor isn't found. See Troubleshooting.

## Reading the output (one line every 0.1 s)

| Field | Unit | Meaning | Lying flat and still |
|---|---|---|---|
| `acc x/y/z` | milli-g | Acceleration, **including gravity**. 1000 mg = 1 g. | about `0 / 0 / ±1000` |
| `gyro x/y/z` | °/s | Rotation speed around each axis (bias already removed) | about `0.0` |
| `mag x/y/z` | milli-gauss | Earth's magnetic field (a few hundred mG). Metal nearby changes it. | depends on direction |
| `pitch` | ° | Tilt forward/back. Smooth, doesn't drift. | about 0 |
| `roll` | ° | Tilt left/right. Smooth, doesn't drift. | about 0 |
| `yaw` | ° | Turn around the vertical axis, gyro only, **drifts slowly**. B1 resets it to 0. | 0 after B1 |
| `heading` | ° (0–360) | Compass direction. Uncalibrated, so take it as a rough value. | stays put while still |

**How the angles are computed** (`src/orientation.cpp`, useful for the exam):
- **Pitch and roll** use a **complementary filter**: each step, 98 % comes from the gyro (integrated: smooth but drifting) and 2 % from the accelerometer's gravity direction (no drift, but noisy and wrong while you shake it). Together they're smooth and stable.
- **Yaw** can't be corrected by gravity (gravity points along that axis), so it's the gyro alone, and it drifts a few degrees per minute.
- **Heading** comes from the magnetometer, **tilt-compensated**: the field is rotated back to "flat" using pitch and roll, so tilting alone doesn't change it.

## Movement checklist (also checks the axis directions)

Hold the sensor flat, chip up, the printed **X arrow** pointing away from you. Press **B1** and keep it still for 2 s.

| # | Do this | Expect |
|---|---|---|
| 1 | Lie it flat and still | acc z ≈ ±1000, gyro ≈ 0, pitch/roll ≈ 0 |
| 2 | Tilt the front (X arrow) **down** | pitch changes steadily, towards about ±90° when vertical. roll stays about 0. |
| 3 | Tilt it to the **right** | roll changes, towards ±90°. pitch stays about 0. |
| 4 | Turn it flat on the table, about a quarter turn | yaw changes by about ±90° and heading by about 90° |
| 5 | Shake it | acc jumps (up to ±4000 mg). Pitch/roll stay fairly calm. |
| 6 | Tilt it and hold | the angle stays put (no creeping) |
| 7 | Press **B1** | "Calibrating…", then `yaw` is back to 0 |

**If an angle moves the wrong way** (it reads negative where you expect positive, or it jumps back while you tilt), flip its sign in **one place**: `PITCH_RATE_SIGN` / `ROLL_RATE_SIGN` / `YAW_RATE_SIGN` at the top of `src/orientation.cpp`. Write down which ones you changed.

## Troubleshooting

| Problem | Fix |
|---|---|
| `[no answer]` on both chips, green LED blinks fast | Check the 4 wires: 3V→3V3, GND, SDA→D14, SCL→D15. Crocodile clips often touch two pads at once. If the wiring is right, add **4.7 kΩ pull-up resistors** (yellow-violet-red) from SDA to 3V3 and from SCL to 3V3. |
| Only one chip answers, or wrong IDs | Rare: the board may use the other addresses. Change `0x1D` → `0x1E` and/or `0x6B` → `0x6A` in `src/lsm9ds0.cpp`. |
| `I2C read error (loose wire?)` while running | A wire moved. Soldered wires fix this for good. |
| yaw creeps steadily | Normal gyro drift. Press B1 while holding it still. If it's fast (> 1°/s), it moved during calibration, so redo it. |
| heading is far off or jumps around | The magnetometer is uncalibrated, and metal, magnets or the laptop disturb it. Move away from them. A calibration step can come later if we need the heading. |
| Garbage characters in the console | Wrong speed. This program uses **115200** (`./flash.sh motion -m` sets it). The other projects use 9600. |

## Code layout

Split into components, because there are three separate concerns and the BLE step will add a fourth:

| File | What it does |
|---|---|
| `src/lsm9ds0.h/.cpp` | Sensor driver: I2C addresses, WHO_AM_I check, register setup (accelerometer ±4 g @ 100 Hz, gyroscope ±500 °/s @ 95 Hz, magnetometer ±4 gauss @ 50 Hz), reading and scaling (little-endian) |
| `src/orientation.h/.cpp` | Angle maths: complementary filter, yaw integration, tilt-compensated heading, gyro bias |
| `src/main.cpp` | Start-up, gyro calibration, the 100 Hz loop, B1, printing (fixed-point, since Mbed OS 6's `printf` has no `%f`) |

## Next steps (if we keep the idea)

1. **BLE:** device name `IoT-Motion`, service `0000c000-74c5-4dc0-aeb0-3b8180d4be95`. For example, one notify characteristic `0000c001-…` with pitch, roll and yaw as **3 × int16 little-endian, hundredths of a degree** (6 bytes), sent about 20–50 times a second, plus maybe a "shake" event.
2. **App:** subscribe to it and drive an animation or game from pitch/roll/yaw.
3. Optional: magnetometer calibration (rotate it in all directions for 15 s) if a stable compass heading turns out to matter.
