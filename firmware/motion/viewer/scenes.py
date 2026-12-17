"""
The two scenes. Each one gets the device's angles and draws itself with the Engine.

  ObjectScene  a 3D "controller" that copies the device's orientation (pitch / roll / yaw)
  PlateScene   a plate you tilt with the device; a ball rolls on it. Roll it onto the target!

How the device's axes map to the screen (OpenGL: X right, Y up, -Z into the screen):
  device X (the printed arrow, "forward")  ->  -Z  (into the screen)
  device Y (left)                          ->  -X
  device Z (up, out of the chip)           ->  +Y
The rotations use the firmware's order: yaw, then pitch, then roll.
"""

import math
import random

from OpenGL.GL import glPopMatrix, glPushMatrix, glRotatef, glTranslatef

# Flip an axis here (or with --flip pitch,roll,yaw) if the picture moves the wrong way.
SIGNS = {"pitch": 1.0, "roll": 1.0, "yaw": 1.0}


def apply_flips(names):
    for name in names:
        if name in SIGNS:
            SIGNS[name] = -SIGNS[name]


def rotate_like_device(pitch, roll, yaw):
    """Apply the device's orientation to the current OpenGL matrix (yaw -> pitch -> roll)."""
    glRotatef(SIGNS["yaw"] * yaw, 0, 1, 0)        # about device Z = screen +Y (up)
    glRotatef(SIGNS["pitch"] * pitch, -1, 0, 0)   # about device Y = screen -X; + = nose down
    glRotatef(SIGNS["roll"] * roll, 0, 0, -1)     # about device X = screen -Z; + = right side down


def _angle_lerp(a, b, k):
    """Move angle a towards b by fraction k, the short way round (179 -> -179 is 2 degrees)."""
    d = (b - a + 180.0) % 360.0 - 180.0
    return a + d * k


class Smoother:
    """The firmware sends 25 updates/s but we draw 60 frames/s: glide between updates."""

    def __init__(self):
        self.pitch = self.roll = self.yaw = 0.0
        self.first = True

    def update(self, reading, dt, time_constant=0.05):
        if reading is None:
            return
        if self.first:
            self.pitch, self.roll, self.yaw = reading.pitch, reading.roll, reading.yaw
            self.first = False
        k = 1.0 - math.exp(-dt / time_constant)
        self.pitch = _angle_lerp(self.pitch, reading.pitch, k)
        self.roll = _angle_lerp(self.roll, reading.roll, k)
        self.yaw = _angle_lerp(self.yaw, reading.yaw, k)


class ObjectScene:
    title = "Object: the box copies the device"

    def __init__(self):
        self.angles = Smoother()

    def reset(self):
        self.angles = Smoother()

    def update(self, reading, dt):
        self.angles.update(reading, dt)

    def draw(self, engine):
        engine.begin_frame(eye=(4.2, 3.4, 5.6), target=(0.0, -0.2, -0.4))   # 3/4 view from behind-right
        engine.draw_grid(size=8, step=1, y=-1.6)
        glPushMatrix()
        glTranslatef(-3.6, -1.59, 2.2)
        engine.draw_axes(0.9)                    # world axes in a corner, for reference
        glPopMatrix()

        a = self.angles
        glPushMatrix()
        rotate_like_device(a.pitch, a.roll, a.yaw)
        # The "controller": long along device X (screen -Z), flat like the sensor board
        engine.draw_box(1.4, 0.3, 2.4, {
            "top": (0.30, 0.55, 0.95),       # device +Z (chip side)
            "bottom": (0.20, 0.22, 0.28),
            "front": (0.95, 0.30, 0.25),     # where the X arrow points
            "back": (0.55, 0.55, 0.60),
            "left": (0.30, 0.80, 0.45),      # device +Y
            "right": (0.85, 0.75, 0.30),
        })
        glPushMatrix()
        glTranslatef(0, 0.16, -0.4)
        engine.draw_disc(0.35, (0.95, 0.95, 0.95))      # the round FLORA board on top
        glPopMatrix()
        glTranslatef(0, 0, -1.2)                         # front face of the box
        engine.draw_arrow(1.2, 0.05, (0.95, 0.30, 0.25))  # the X arrow, sticking out the front
        glPopMatrix()

    def hud(self):
        return []


class PlateScene:
    title = "Plate: tilt to roll the ball onto the green target"
    HALF = 3.0              # plate goes from -3 to +3 in X and Z
    BALL_R = 0.28
    TARGET_R = 0.45
    MAX_TILT = 25.0         # degrees

    def __init__(self):
        self.angles = Smoother()
        self.reset()

    def reset(self):
        self.x = self.z = 0.0          # ball position on the plate
        self.vx = self.vz = 0.0
        self.score = 0
        self._new_target()

    def _new_target(self):
        limit = self.HALF - self.TARGET_R - 0.2
        while True:
            self.tx, self.tz = random.uniform(-limit, limit), random.uniform(-limit, limit)
            if math.hypot(self.tx - self.x, self.tz - self.z) > 2.0:
                return

    def _tilt(self):
        clamp = lambda v: max(-self.MAX_TILT, min(self.MAX_TILT, v))
        return clamp(SIGNS["pitch"] * self.angles.pitch), clamp(SIGNS["roll"] * self.angles.roll)

    def update(self, reading, dt):
        self.angles.update(reading, dt)
        pitch, roll = self._tilt()
        # Gravity along the tilted plate (worked out from the same rotations as the drawing):
        # pitch (nose down) pushes the ball to -Z (away), roll (right side down) pushes it to +X.
        g = 9.0
        th, ph = math.radians(pitch), math.radians(roll)
        ax = g * math.cos(th) * math.sin(ph)
        az = -g * math.sin(th)
        dt = min(dt, 0.05)
        self.vx = (self.vx + ax * dt) * (1.0 - 0.6 * dt)    # 0.6: rolling friction
        self.vz = (self.vz + az * dt) * (1.0 - 0.6 * dt)
        self.x += self.vx * dt
        self.z += self.vz * dt
        limit = self.HALF - self.BALL_R
        if abs(self.x) > limit:                               # bounce off the walls
            self.x = math.copysign(limit, self.x)
            self.vx = -0.5 * self.vx
        if abs(self.z) > limit:
            self.z = math.copysign(limit, self.z)
            self.vz = -0.5 * self.vz
        if math.hypot(self.x - self.tx, self.z - self.tz) < self.TARGET_R:
            self.score += 1
            self._new_target()

    def draw(self, engine):
        engine.begin_frame(eye=(0.0, 8.6, 8.4), target=(0.0, -0.6, -0.6))
        engine.draw_grid(size=10, step=1, y=-2.5)
        pitch, roll = self._tilt()
        glPushMatrix()
        rotate_like_device(pitch, roll, 0.0)              # the plate ignores yaw
        engine.draw_box(self.HALF * 2, 0.2, self.HALF * 2, {
            "top": (0.62, 0.48, 0.32), "bottom": (0.30, 0.22, 0.15),
            "front": (0.50, 0.38, 0.25), "back": (0.50, 0.38, 0.25),
            "left": (0.45, 0.34, 0.22), "right": (0.45, 0.34, 0.22),
        })
        for sx, sz, w, d in ((0, -1, 2, 0.15), (0, 1, 2, 0.15), (-1, 0, 0.15, 2), (1, 0, 0.15, 2)):
            glPushMatrix()                                  # four low walls
            glTranslatef(sx * self.HALF, 0.2, sz * self.HALF)
            engine.draw_box(w * self.HALF + 0.15, 0.25, d * self.HALF + 0.15,
                            {k: (0.40, 0.29, 0.18) for k in ("top", "bottom", "front", "back", "left", "right")})
            glPopMatrix()
        glPushMatrix()
        glTranslatef(self.tx, 0.0, self.tz)
        engine.draw_disc(self.TARGET_R, (0.25, 0.85, 0.40), y=0.105)
        glPopMatrix()
        glPushMatrix()
        glTranslatef(self.x, 0.1 + self.BALL_R, self.z)
        engine.draw_sphere(self.BALL_R, (0.85, 0.85, 0.92))
        glPopMatrix()
        glPopMatrix()

    def hud(self):
        return [f"Score: {self.score}   (R = reset)"]
