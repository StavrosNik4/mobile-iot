#!/usr/bin/env python3
"""
Motion viewer: shows the LSM9DS0 controller (firmware/motion) in 3D.

  python viewer.py                          live from the board (auto-detects /dev/ttyACM*)
  python viewer.py --port /dev/ttyACM0      live, explicit port
  python viewer.py --replay samples/output_2026-12-17.txt --rate 10
  python viewer.py --keyboard               no board: arrows tilt, Q/E turn

Keys: Tab = switch scene, R = reset scene, Esc = quit.
Step-by-step instructions: README.md (same folder).
"""

import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_SAMPLE = os.path.join(HERE, "samples", "output_2026-12-17.txt")


def selftest(path):
    """No window: check that every data line of a log can be parsed (used to test the parser)."""
    from data_source import looks_like_data, parse_line
    readings, rejects, status = [], [], []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            r = parse_line(line)
            if r:
                readings.append(r)
            elif looks_like_data(line):
                rejects.append(line.rstrip())
            elif line.strip():
                status.append(line.rstrip())
    print(f"{path}: {len(readings)} data lines, {len(rejects)} rejected, {len(status)} status lines")
    for line in rejects[:5]:
        print("  REJECTED:", line)
    if readings:
        for name in ("pitch", "roll", "yaw", "heading"):
            values = [getattr(r, name) for r in readings]
            print(f"  {name:8s} min {min(values):7.1f}  max {max(values):7.1f}")
    return 0 if readings and not rejects else 1


def make_source(args):
    from data_source import KeyboardSource, ReplaySource, SerialSource, find_serial_port
    if args.keyboard:
        return KeyboardSource()
    if args.replay:
        return ReplaySource(args.replay, args.rate)
    port = args.port or find_serial_port()
    if not port:
        sys.exit("No board found (no /dev/ttyACM*). Plug it in, or use --replay FILE / --keyboard.")
    try:
        return SerialSource(port, args.baud)
    except Exception as exc:
        sys.exit(f"Can't open {port}: {exc}\n"
                 "Is a serial monitor (pio device monitor / flash.sh -m) still open? Close it first.\n"
                 "'Permission denied': add yourself to the dialout group (see README).")


def main():
    parser = argparse.ArgumentParser(description="3D viewer for the motion-controller firmware")
    parser.add_argument("--port", help="serial port (default: auto-detect /dev/ttyACM*)")
    parser.add_argument("--baud", type=int, default=115200, help="must match the firmware (115200)")
    parser.add_argument("--replay", metavar="FILE", help="play a saved log instead of the board")
    parser.add_argument("--rate", type=float, default=25.0, help="replay speed in lines/s (10 for old logs)")
    parser.add_argument("--keyboard", action="store_true", help="no board: control with the keyboard")
    parser.add_argument("--scene", choices=("object", "plate"), default="object")
    parser.add_argument("--flip", default="", help="comma list of axes to reverse: pitch,roll,yaw")
    parser.add_argument("--screenshot", metavar="PNG", help="(testing) save a picture after --frames, then quit")
    parser.add_argument("--frames", type=int, default=90, help="frames to render before --screenshot")
    parser.add_argument("--selftest", nargs="?", const=DEFAULT_SAMPLE, metavar="FILE",
                        help="(testing) parse a log without opening a window")
    args = parser.parse_args()

    if args.selftest:
        return selftest(args.selftest)

    import pygame
    from engine import Engine
    from scenes import ObjectScene, PlateScene, apply_flips

    apply_flips([f.strip() for f in args.flip.split(",") if f.strip()])
    source = make_source(args)
    engine = Engine()
    scenes = [ObjectScene(), PlateScene()]
    current = 0 if args.scene == "object" else 1
    clock = pygame.time.Clock()
    frames = 0

    try:
        while True:
            dt = clock.tick(60) / 1000.0
            for event in pygame.event.get():
                if event.type == pygame.QUIT or (event.type == pygame.KEYDOWN and event.key == pygame.K_ESCAPE):
                    return 0
                if event.type == pygame.KEYDOWN and event.key == pygame.K_TAB:
                    current = 1 - current
                if event.type == pygame.KEYDOWN and event.key == pygame.K_r:
                    scenes[current].reset()

            source.update(pygame.key.get_pressed(), dt)
            reading = source.latest()
            scene = scenes[current]
            scene.update(reading, dt)
            scene.draw(engine)

            hud = [scene.title + "   [Tab: other scene, Esc: quit]", f"Source: {source.name}"]
            if reading is None:
                hud.append("Waiting for data lines from the board...")
            else:
                hud.append(f"Data: {source.rate():4.1f} lines/s")
                hud.append(f"pitch {reading.pitch:6.1f}   roll {reading.roll:6.1f}   "
                           f"yaw {reading.yaw:6.1f}   heading {reading.heading:5.1f}")
                hud.append(f"acc {reading.acc[0]:6.0f} {reading.acc[1]:6.0f} {reading.acc[2]:6.0f} mg")
            hud += scene.hud()
            engine.draw_text_lines(hud)
            if source.status():
                engine.draw_text("Board: " + source.status()[:110], 14, engine.height - 34, (255, 210, 120))
            frames += 1
            if args.screenshot and frames >= args.frames:
                engine.screenshot(args.screenshot)       # before end_frame: read the frame just drawn
                print(f"saved {args.screenshot} after {frames} frames "
                      f"(data rate {source.rate():.1f}/s, reading: {reading})")
                return 0
            engine.end_frame()
    finally:
        source.close()
        pygame.quit()


if __name__ == "__main__":
    sys.exit(main())
