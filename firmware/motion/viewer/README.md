# Motion viewer (Python + OpenGL)

A small 3D program that shows the motion controller (`firmware/motion`) live on the PC. Use it to check that the angles are right, and to get a feel for what the Android app could do later.

- **Object scene:** a 3D "controller" (blue top = chip side, red arrow = the sensor's printed **X arrow**) copies the device's pitch, roll and yaw.
- **Plate scene:** a plate you tilt with the device. A ball rolls on it; roll it onto the target to score. Each target has a **countdown** (10 s, 0.5 s less per point, at least 4 s; the target turns green → yellow → red). Missing it costs one of **3 lives**, and the plate flashes red. The **target shrinks** as the score grows (radius 0.65 → 0.30). At 0 lives: **game over**.

It reads exactly the lines the firmware prints on USB, so nothing extra runs on the board. It's built like a tiny graphics-course engine: pygame for the window and keys, OpenGL's classic fixed pipeline for drawing (camera, one light, boxes/spheres/discs, text).

| File | What it does |
|---|---|
| `viewer.py` | Entry point: options, main loop, on-screen info |
| `engine.py` | Mini graphics engine: window, camera, light, shapes, text, screenshots |
| `scenes.py` | The two scenes (+ the device → screen axis mapping and `--flip`) |
| `data_source.py` | Where data comes from: the board (USB), a saved log, or the keyboard |
| `samples/output_2026-12-17.txt` | A real log from the first board test, for replaying without hardware |

## Step by step

### 1. One-time setup (each PC)
Linux/macOS, from the repo root:
```sh
cd firmware/motion/viewer
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt        # pygame, PyOpenGL, pyserial, numpy
.venv/bin/python viewer.py --selftest           # should say: 106 data lines, 0 rejected
```
`.venv/` is git-ignored, so every teammate creates their own.

**Linux, once:** to open the board's USB port without `sudo`, your user must be in the `dialout` group:
`sudo usermod -aG dialout $USER`, then log out and back in. Check with `groups`.

### 2. Flash the firmware (if it isn't already on the board)
```sh
cd firmware
./flash.sh motion
```
The sensor must be wired as in `firmware/motion/README.md` (3V→3V3, GND, SDA→D14, SCL→D15).

### 3. Close every serial monitor
**Only one program at a time can use the board's USB port.** Quit `pio device monitor` / `./flash.sh … -m` (Ctrl+C) before starting the viewer, and quit the viewer before opening the monitor again.

### 4. Start the viewer
```sh
cd firmware/motion/viewer
.venv/bin/python viewer.py                      # finds /dev/ttyACM0 by itself
# or: .venv/bin/python viewer.py --port /dev/ttyACM0
```
The top-left text should say `Source: serial /dev/ttyACM0 @ 115200` and **`Data: 25.0 lines/s`**.

### 5. Calibrate the gyroscope (every time, about 2 s)
Put the sensor **flat and still**, chip up, with the X arrow pointing at the screen, and **press B1 briefly** (the blue button). The green LED lights for 2 s, the bottom line shows `Board: Yaw set to 0`, and the box faces straight ahead.

### 6. Calibrate the compass (after every power-up, about 15 s)
Without it, yaw slowly drifts. With it, yaw is corrected by the compass and stays put.
1. **Hold B1** until the green LED lights up (2 s), then **release**.
2. For **15 s** (the LED blinks), **turn the sensor slowly in every direction**: every side facing up at least once, like drawing a ball in the air.
3. The bottom line shows `Compass calibrated: heading + yaw correction ON`. If it says **`REFUSED: not turned enough`**, do it again and turn it more.
4. Press B1 briefly once more, to zero the yaw.

Do this **away from the laptop, phone and anything metal or magnetic**.

### 7. Try it
- **Object scene:** tilt forward/back and left/right, and turn it flat. The box must follow the same way (see "Wrong direction" below).
- **Tab** switches to the **plate scene**: tilt the sensor to roll the ball onto the target before its timer runs out. **R** restarts the game. **Esc** quits.
- **Yaw test:** turn the sensor about 90° flat, wave it around wildly for a few seconds, then put it back where it started. **Yaw should come back to about 0**: within a few degrees without the compass calibration, and close to 0 with it.

### 8. Without the board
```sh
.venv/bin/python viewer.py --replay samples/output_2026-12-17.txt --rate 10   # replay the first test log
.venv/bin/python viewer.py --keyboard                                         # arrows tilt, Q/E turn, Space levels
```
Old logs were printed at 10 lines/s, so use `--rate 10` for them. New ones are 25/s (the default).
To record a new log: `pio device monitor -d motion | tee my_log.txt` (in `firmware/`).

## Options

| Option | Meaning |
|---|---|
| `--port /dev/ttyACM0` | Which USB port (default: auto-detect) |
| `--baud 115200` | Must match the firmware (115200) |
| `--scene object` / `plate` | Which scene to start with |
| `--replay FILE --rate N` | Play a saved log, N lines/s |
| `--keyboard` | Fake device controlled by the keyboard |
| `--flip pitch,roll,yaw` | Reverse one or more axes on screen (no reflashing needed) |
| `--selftest [FILE]` | (Testing) parse a log without opening a window |
| `--screenshot out.png --frames N` | (Testing) save a picture after N frames and quit |

## Troubleshooting

| Problem | Fix |
|---|---|
| `No board found` | Plug in the board. Check `ls /dev/ttyACM*`. Or use `--replay` / `--keyboard`. |
| `Can't open /dev/ttyACM0 … busy` | A serial monitor is still open (step 3). Close it. |
| `Permission denied` | Join the `dialout` group (step 1) and log in again. |
| `Waiting for data lines…` forever | The board isn't running `motion`, the sensor isn't found (the green LED blinks fast; check the wiring), or the baud rate is wrong. |
| `Data:` well below 25 lines/s | A USB hub or another program reading the port. Also check the firmware is the latest (`./flash.sh motion`). |
| **Wrong direction** (you tilt right and the box tilts left) | Start with `--flip roll` (or `pitch`, `yaw`, comma-separated). If it's right in the viewer, it's right for the app too, so write down which flips you needed. |
| Box slowly turns by itself | Yaw drift: press B1 briefly with the sensor still, and do the compass calibration (step 6). |
| Yaw jumps back while you turn (after the compass calibration) | The compass-to-yaw direction is reversed for this sensor: set `HEADING_TO_YAW_SIGN = -1.0f` in `firmware/motion/src/orientation.cpp` and reflash. |
| Black window or OpenGL errors | Update the graphics drivers. On Linux, `glxinfo -B` should show a real GPU. |

## How it was tested (2026-12-17)
- `--selftest` on the sample log: 106/106 lines parsed.
- Screenshots of both scenes from the replay and from `--keyboard` were checked by eye. The box tilts right-side-down for roll +23°, and the ball rolls to the low side.
- **Live with the board:** 25.0 lines/s in the viewer, and both scenes follow the sensor.
