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
Sensor OK (+-4 g, +-2000 deg/s, +-4 gauss)
Calibrating the gyroscope: keep the sensor STILL for 2 s...     (green LED on)
Gyro bias (x10, deg/s): x=10 y=-6 z=-23 - done
Running: 25 lines/s. B1 short press = re-calibrate gyro + yaw 0, hold B1 2 s = compass calibration.
acc[mg] x=   -12 y=    31 z=  1003 | gyro[dps] x=   0.1 ... | pitch=   0.7 roll=   1.8 yaw=   0.0 heading= 143.2
```

**If you see `[no answer]` and the green LED blinks fast,** the sensor isn't found. See Troubleshooting.

**To see it in 3D**, close the console (Ctrl+C) and run the Python viewer: [`viewer/README.md`](viewer/README.md).

## The blue button B1

| Press | What happens |
|---|---|
| **Short** (< 1 s) | Gyro re-calibration (keep it **still** for 2 s, green LED on), then **yaw = 0**. Do it whenever yaw has drifted, or to choose the "straight ahead" direction. |
| **Hold ≥ 2 s**, release when the green LED lights | **Compass calibration**, 15 s with the LED blinking. **Turn the sensor slowly in every direction** (every side up once, like drawing a ball in the air), away from the laptop and metal. It prints the progress every 3 s and the result: `Compass calibrated: heading + yaw correction ON`, or `REFUSED: not turned enough`, which means try again. |

The compass calibration is **lost at every reset or power-up**, so redo it each session. After it, press B1 briefly once to zero the yaw.

## Reading the output (25 lines per second)

| Field | Unit | Meaning | Lying flat and still |
|---|---|---|---|
| `acc x/y/z` | milli-g | Acceleration, **including gravity**. 1000 mg = 1 g. | about `0 / 0 / ±1000` |
| `gyro x/y/z` | °/s | Rotation speed around each axis (bias already removed) | about `0.0` |
| `mag x/y/z` | milli-gauss | Earth's magnetic field (a few hundred mG). Metal nearby changes it. | depends on direction |
| `pitch` | ° | Tilt forward/back. Smooth, doesn't drift. | about 0 |
| `roll` | ° | Tilt left/right. Smooth, doesn't drift. | about 0 |
| `yaw` | ° | Turn around the vertical axis. Gyro, tilt-corrected; after the compass calibration it's also held in place by the compass, so it doesn't drift. A short B1 press sets it to 0. | 0 after B1 |
| `heading` | ° (0–360) | Compass direction (grows counter-clockwise, like yaw). **Only meaningful after the compass calibration.** | stays put while still |

**How the angles are computed** (`src/orientation.cpp`, useful for the exam):
- **Pitch and roll** use a **complementary filter**: each step, 98 % comes from the gyro (integrated: smooth but drifting) and 2 % from the accelerometer's gravity direction (no drift, but noisy and wrong while you shake it). Together they're smooth and stable.
- **The gyro rates are tilt-corrected** (the Euler-angle rate equations). When the sensor is tilted, a turn around the vertical shows up on several gyro axes, so you can't use one gyro axis per angle. Using only gyro Z made yaw drift about 170° in the first test. In a simulation of the same kind of motion, the old way ended 85° off and the new way 1° off.
- **Yaw** can't be corrected by gravity (gravity points along that axis). So after the **compass calibration**, it's pulled 1 % per step towards the compass direction, the same complementary-filter idea as pitch/roll. That removes the drift (simulated: 27° drift without the compass, 0.1° with it). The compass is ignored while its field strength looks wrong (±25 %), for example near metal.
- **Heading** comes from the magnetometer, **tilt-compensated**: the field is rotated back to "flat" using pitch and roll, so tilting alone doesn't change it.
- **The compass calibration** records each magnetometer axis's min/max while you turn the sensor. The middle of each range is the **hard-iron offset** (constant magnetism from the board, solder and wires), which gets subtracted. Scaling the three ranges to the same size is a simple **soft-iron** correction. Before calibration, the first test's field strength swung between 530 and 1148 mG, when it should be constant (Earth: about 450 mG).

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
| 7 | Press **B1** briefly | "Calibrating…", then `yaw` is back to 0 |
| 8 | Hold **B1** 2 s, turn it in all directions for 15 s | `Compass calibrated…`. Then turn it 90° and back, wave it around, and put it back: yaw returns to about 0. |

**If an angle moves the wrong way** (it reads negative where you expect positive, or it jumps back while you tilt), flip its sign in **one place**: `PITCH_RATE_SIGN` / `ROLL_RATE_SIGN` / `YAW_RATE_SIGN` at the top of `src/orientation.cpp`. Write down which ones you changed.

## Troubleshooting

| Problem | Fix |
|---|---|
| `[no answer]` on both chips, green LED blinks fast | Check the 4 wires: 3V→3V3, GND, SDA→D14, SCL→D15. Crocodile clips often touch two pads at once. If the wiring is right, add **4.7 kΩ pull-up resistors** (yellow-violet-red) from SDA to 3V3 and from SCL to 3V3. |
| Only one chip answers, or wrong IDs | Rare: the board may use the other addresses. Change `0x1D` → `0x1E` and/or `0x6B` → `0x6A` in `src/lsm9ds0.cpp`. |
| `I2C read error (loose wire?)` while running | A wire moved. Soldered wires fix this for good. |
| yaw creeps steadily | Gyro drift: press B1 briefly while holding it still. If it's fast (> 1°/s), it moved during the calibration, so redo it. The compass calibration (hold B1) stops the creep. |
| heading is far off or jumps around | Do the compass calibration (hold B1 2 s), away from the laptop, magnets and metal. |
| `REFUSED: not turned enough` | Some axis changed less than 300 mG: turn the sensor so **every side faces up** at least once during the 15 s. |
| After the compass calibration, yaw "fights" you (snaps back while you turn) | The compass turns the other way on this sensor: set `HEADING_TO_YAW_SIGN = -1.0f` in `src/orientation.cpp` and reflash. |
| Garbage characters in the console | Wrong speed. This program uses **115200** (`./flash.sh motion -m` sets it). The other projects use 9600. |

## Code layout

Split into components, because there are three separate concerns and the BLE step will add a fourth:

| File | What it does |
|---|---|
| `src/lsm9ds0.h/.cpp` | Sensor driver: I2C addresses, WHO_AM_I check, register setup (accelerometer ±4 g @ 100 Hz, gyroscope ±2000 °/s @ 95 Hz, magnetometer ±4 gauss @ 50 Hz), reading and scaling (little-endian) |
| `src/orientation.h/.cpp` | Angle maths: tilt-corrected gyro rates, complementary filters (pitch/roll by the accelerometer, yaw by the compass), compass calibration, tilt-compensated heading, gyro bias |
| `src/main.cpp` | Start-up, gyro + compass calibration, B1 short/long press, the 100 Hz loop on fixed ticks (`sleep_until`, so printing doesn't slow it down), printing 25 lines/s (fixed-point, since Mbed OS 6's `printf` has no `%f`) |
| `viewer/` | Python + OpenGL 3D viewer for the PC ([`viewer/README.md`](viewer/README.md)) |

## Next steps (if we keep the idea)

1. **BLE:** device name `IoT-Motion`, service `0000c000-74c5-4dc0-aeb0-3b8180d4be95`. For example, one notify characteristic `0000c001-…` with pitch, roll and yaw as **3 × int16 little-endian, hundredths of a degree** (6 bytes), sent about 20–50 times a second, plus maybe a "shake" event.
2. **App:** subscribe to it and drive an animation or game from pitch/roll/yaw.
3. Optional: keep the compass calibration over power-ups (save it in flash) instead of redoing it each time.
