"""
Where the motion data comes from. Every source gives the latest Reading (or None)
plus the last status line the firmware printed (for example "Calibrating ...").

  SerialSource    the real board over USB (reads the firmware's text lines)
  ReplaySource    a saved log file, e.g. samples/output_2026-12-17.txt
  KeyboardSource  no board at all: arrow keys tilt, Q/E turn
"""

import glob
import re
import threading
import time
from collections import deque
from dataclasses import dataclass

# One data line from firmware/motion/src/main.cpp (print_line). Keep the two in sync.
_NUM = r"\s*(-?\d+(?:\.\d+)?)"
LINE_RE = re.compile(
    r"acc\[mg\]\s+x=" + _NUM + r"\s+y=" + _NUM + r"\s+z=" + _NUM
    + r"\s*\|\s*gyro\[dps\]\s+x=" + _NUM + r"\s+y=" + _NUM + r"\s+z=" + _NUM
    + r"\s*\|\s*mag\[mG\]\s+x=" + _NUM + r"\s+y=" + _NUM + r"\s+z=" + _NUM
    + r"\s*\|\s*pitch=" + _NUM + r"\s+roll=" + _NUM + r"\s+yaw=" + _NUM + r"\s+heading=" + _NUM
)


@dataclass
class Reading:
    acc: tuple          # milli-g (x, y, z)
    gyro: tuple         # degrees/s
    mag: tuple          # milli-gauss
    pitch: float        # degrees, positive = nose (X arrow) down
    roll: float         # degrees, positive = right side down
    yaw: float          # degrees, positive = turned counter-clockwise (seen from above)
    heading: float      # degrees 0..360


def parse_line(line):
    """Returns a Reading for a data line, or None for anything else (status text, noise)."""
    m = LINE_RE.search(line)
    if not m:
        return None
    v = [float(x) for x in m.groups()]
    return Reading(tuple(v[0:3]), tuple(v[3:6]), tuple(v[6:9]), v[9], v[10], v[11], v[12])


def looks_like_data(line):
    """True if a line was meant to be a data line (used by --selftest to spot parse failures)."""
    return line.lstrip().startswith("acc[mg]")


class Source:
    """Common part: the latest reading, the last status line and the measured lines/s."""

    name = "?"

    def __init__(self):
        self._lock = threading.Lock()
        self._reading = None
        self._status = ""
        self._times = deque(maxlen=200)

    def _got_line(self, line):
        line = line.strip()
        if not line:
            return
        reading = parse_line(line)
        with self._lock:
            if reading:
                self._reading = reading
                self._times.append(time.monotonic())
            elif "|" not in line:
                # Status text from the firmware ("Calibrating ..."). A line with "|" that doesn't
                # parse is a data line cut in half (we connected in the middle of it): ignore it.
                self._status = line

    def latest(self):
        with self._lock:
            return self._reading

    def status(self):
        with self._lock:
            return self._status

    def rate(self):
        """Data lines per second over the last 2 s."""
        now = time.monotonic()
        with self._lock:
            recent = [t for t in self._times if now - t < 2.0]
        return len(recent) / 2.0

    def update(self, keys, dt):
        """Called every frame (only the keyboard source uses it)."""

    def close(self):
        pass


def find_serial_port():
    """The Nucleo shows up as /dev/ttyACM0 on Linux, /dev/cu.usbmodem* on macOS."""
    ports = sorted(glob.glob("/dev/ttyACM*") + glob.glob("/dev/cu.usbmodem*") + glob.glob("/dev/ttyUSB*"))
    return ports[0] if ports else None


class SerialSource(Source):
    def __init__(self, port, baud=115200):
        super().__init__()
        import serial  # imported here so --replay/--keyboard work without pyserial
        self.name = f"serial {port} @ {baud}"
        self._serial = serial.Serial(port, baud, timeout=0.5)
        self._running = True
        self._thread = threading.Thread(target=self._read_loop, daemon=True)
        self._thread.start()

    def _read_loop(self):
        while self._running:
            try:
                raw = self._serial.readline()
            except Exception as exc:          # unplugged, port closed, ...
                with self._lock:
                    self._status = f"serial error: {exc}"
                time.sleep(0.5)
                continue
            if raw:
                self._got_line(raw.decode(errors="replace"))

    def close(self):
        self._running = False
        try:
            self._serial.close()
        except Exception:
            pass


class ReplaySource(Source):
    """Plays a saved log in a loop, `rate` lines per second (25 for new logs, 10 for the first one)."""

    def __init__(self, path, rate=25.0):
        super().__init__()
        self.name = f"replay {path} @ {rate:g}/s"
        with open(path, encoding="utf-8", errors="replace") as f:
            self._lines = [ln for ln in f.read().splitlines() if ln.strip()]
        if not self._lines:
            raise ValueError(f"{path} is empty")
        self._period = 1.0 / rate
        self._next = 0
        self._start = time.monotonic()

    def update(self, keys, dt):
        due = int((time.monotonic() - self._start) / self._period)
        while self._next <= due:
            self._got_line(self._lines[self._next % len(self._lines)])
            self._next += 1


class KeyboardSource(Source):
    """Fake device: arrows tilt (pitch/roll), Q/E turn (yaw), Space levels it."""

    name = "keyboard (arrows = tilt, Q/E = turn, Space = level)"

    def __init__(self):
        super().__init__()
        self._pitch = self._roll = self._yaw = 0.0

    def update(self, keys, dt):
        import pygame
        speed = 60.0 * dt                     # degrees per frame-second
        if keys[pygame.K_UP]:
            self._pitch += speed
        if keys[pygame.K_DOWN]:
            self._pitch -= speed
        if keys[pygame.K_RIGHT]:
            self._roll += speed
        if keys[pygame.K_LEFT]:
            self._roll -= speed
        if keys[pygame.K_q]:
            self._yaw += speed
        if keys[pygame.K_e]:
            self._yaw -= speed
        if keys[pygame.K_SPACE]:
            self._pitch = self._roll = 0.0
        self._pitch = max(-89.0, min(89.0, self._pitch))
        self._yaw = (self._yaw + 180.0) % 360.0 - 180.0
        with self._lock:
            self._reading = Reading((0.0, 0.0, 1000.0), (0.0, 0.0, 0.0), (0.0, 0.0, 0.0),
                                    self._pitch, self._roll, self._yaw, self._yaw % 360.0)
            self._times.append(time.monotonic())
