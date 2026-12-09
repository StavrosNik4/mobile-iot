#!/usr/bin/env python3
"""
Live picture of the simulated NUCLEO-F401RE.

Starts Renode in the background (or attaches to one that's already running, e.g. a
PlatformIO debug session) and draws the board: the green LED LD2 follows the
firmware, the blue USER button (B1) and black RESET button (B2) can be clicked,
and the serial console (USART2, where printf goes) is shown on the right.

Run from the firmware/ folder, after `pio run`:
    python3 sim/board_view.py              # start the simulation and show the board
    python3 sim/board_view.py --attach     # show the board for a running `pio debug`
    python3 sim/board_view.py --selftest 3 # no window: run 3 s, print LED changes

Only the Python standard library is used (tkinter for the window).
"""

import argparse
import os
import queue
import re
import shutil
import socket
import subprocess
import sys
import threading
import time

SIM_DIR = os.path.dirname(os.path.abspath(__file__))
FIRMWARE_DIR = os.path.dirname(SIM_DIR)
DEFAULT_ELF = os.path.join(FIRMWARE_DIR, ".pio", "build", "nucleo_f401re", "firmware.elf")
RENODE_LOG = os.path.join(FIRMWARE_DIR, ".pio", "board_view_renode.log")

PROMPT_RE = re.compile(r"\(([^()\s]+)\) $")
VTIME_RE = re.compile(r"Elapsed Virtual Time: (\d+):(\d+):(\d+(?:\.\d+)?)")


# --------------------------------------------------------------------------- Renode


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def find_renode():
    for path in (shutil.which("renode"), os.path.expanduser("~/.local/opt/renode/renode")):
        if path and os.path.exists(path):
            return path
    sys.exit("Renode not found. Install it in ~/.local/opt/renode (see TESTING.txt).")


class Monitor:
    """Talks to the Renode monitor over its telnet port (one command at a time)."""

    def __init__(self, port, timeout=30.0):
        deadline = time.time() + timeout
        while True:
            try:
                self.sock = socket.create_connection(("127.0.0.1", port), timeout=2)
                break
            except OSError:
                if time.time() > deadline:
                    raise RuntimeError("Could not connect to the Renode monitor on port %d" % port)
                time.sleep(0.2)
        self.sock.settimeout(None)
        self.lock = threading.Lock()
        self._buf = b""
        self._read_until_prompt(timeout=timeout)  # banner

    def _read_until_prompt(self, timeout=30.0):
        self.sock.settimeout(timeout)
        try:
            while True:
                text = self._buf.decode("utf-8", "replace")
                if PROMPT_RE.search(text):
                    self._buf = b""
                    return text
                chunk = self.sock.recv(4096)
                if not chunk:
                    raise ConnectionError("Renode closed the monitor connection")
                # Drop telnet negotiation bytes (IAC sequences)
                chunk = re.sub(rb"\xff[\xfb-\xfe].|\xff[\xf0-\xfa]", b"", chunk)
                self._buf += chunk
        finally:
            self.sock.settimeout(None)

    def run(self, command, timeout=30.0):
        """Send one monitor command and return its output (without echo and prompt)."""
        with self.lock:
            self.sock.sendall((command + "\n").encode())
            text = self._read_until_prompt(timeout)
        lines = text.replace("\r", "").split("\n")
        if lines and lines[0].strip() == command.strip():
            lines = lines[1:]
        if lines and PROMPT_RE.search(lines[-1]):
            lines = lines[:-1]
        return "\n".join(lines).strip()

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


class Simulation:
    """Owns the Renode process (unless attaching), the monitor and the UART socket."""

    def __init__(self, attach_port=None, elf=DEFAULT_ELF):
        self.proc = None
        self.attached = attach_port is not None
        self.events = queue.Queue()  # ("led", bool, sim_seconds) / ("uart", text) / ("time", seconds)

        if self.attached:
            port = attach_port
        else:
            if not os.path.exists(elf):
                sys.exit("Firmware not built: %s\nRun `pio run` first." % elf)
            port = free_port()
            os.makedirs(os.path.dirname(RENODE_LOG), exist_ok=True)
            self.log = open(RENODE_LOG, "w")
            self.proc = subprocess.Popen(
                [find_renode(), "--disable-gui", "--plain", "--port", str(port)],
                stdout=self.log, stderr=subprocess.STDOUT, cwd=FIRMWARE_DIR,
            )
        self.mon = Monitor(port)

        if not self.attached:
            self.mon.run('$elf=@%s' % elf)
            out = self.mon.run("include @%s" % os.path.join(SIM_DIR, "machine.resc"), timeout=120)
            if "error" in out.lower():
                raise RuntimeError("Renode could not load the board:\n" + out)
        self.mon.run("mach set 0")

        # Serial console: expose USART2 on a local TCP port and read from it
        self.uart_port = free_port()
        name = "board_view_uart_%d" % self.uart_port
        self.mon.run('emulation CreateServerSocketTerminal %d "%s" false' % (self.uart_port, name))
        self.mon.run("connector Connect sysbus.usart2 %s" % name)
        threading.Thread(target=self._uart_reader, daemon=True).start()

        if not self.attached:
            self.mon.run("start")

        self._stop = threading.Event()
        threading.Thread(target=self._poller, daemon=True).start()

    # -- background threads

    def _uart_reader(self):
        try:
            sock = socket.create_connection(("127.0.0.1", self.uart_port), timeout=10)
            sock.settimeout(None)
            while True:
                data = sock.recv(1024)
                if not data:
                    return
                self.events.put(("uart", data.decode("utf-8", "replace")))
        except OSError:
            return

    def _poller(self):
        last_led = None
        last_time_poll = 0.0
        while not self._stop.is_set():
            try:
                state = self.mon.run("sysbus.gpioPortA.UserLED State", timeout=5) == "True"
                if state != last_led:
                    self.events.put(("led", state, self.sim_time()))
                    last_led = state
                if time.time() - last_time_poll > 0.25:
                    t = self.sim_time()
                    if t is not None:
                        self.events.put(("time", t))
                    last_time_poll = time.time()
            except (OSError, ConnectionError, RuntimeError):
                self.events.put(("closed",))
                return
            time.sleep(0.02)

    def sim_time(self):
        """Simulated (virtual) time in seconds, or None if unavailable."""
        m = VTIME_RE.search(self.mon.run("machine ElapsedVirtualTime", timeout=5))
        if not m:
            return None
        h, mi, s = m.groups()
        return int(h) * 3600 + int(mi) * 60 + float(s)

    # -- actions (safe to call from the UI thread)

    def command(self, cmd):
        threading.Thread(target=lambda: self._safe(cmd), daemon=True).start()

    def _safe(self, cmd):
        try:
            self.mon.run(cmd)
        except (OSError, ConnectionError, RuntimeError):
            pass

    def close(self):
        self._stop.set()
        if self.proc:
            try:
                self.mon.sock.sendall(b"quit\n")
            except OSError:
                pass
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.kill()
        self.mon.close()


# --------------------------------------------------------------------------- self-test


def selftest(seconds, attach_port, elf):
    sim = Simulation(attach_port, elf)
    print("Simulation running for %.1f s ..." % seconds)
    changes, uart = [], ""
    end = time.time() + seconds
    while time.time() < end:
        try:
            ev = sim.events.get(timeout=0.1)
        except queue.Empty:
            continue
        if ev[0] == "led":
            changes.append(ev)
            print("  LED %-3s  (sim time %.3f s)" % ("ON" if ev[1] else "OFF", ev[2] or 0.0))
        elif ev[0] == "uart":
            uart += ev[1]
    sim.close()
    if uart:
        print("Serial output:\n" + uart)
    toggles = max(0, len(changes) - 1)
    print("LED toggles: %d" % toggles)
    return 0 if toggles >= 2 else 1


# --------------------------------------------------------------------------- window


def run_window(attach_port, elf, snapshot=None):
    import tkinter as tk
    from tkinter import ttk

    sim = Simulation(attach_port, elf)

    S = 6.0  # pixels per millimetre (Nucleo-64 is 70 x 82.5 mm)
    M = 24  # margin

    def X(mm):
        return M + mm * S

    def Y(mm):
        return M + 18 + mm * S

    root = tk.Tk()
    root.title("NUCLEO-F401RE (Renode simulation)" + (" - attached" if sim.attached else ""))
    root.configure(bg="#2b2d31")

    cv = tk.Canvas(root, width=X(70) + M, height=Y(82.5) + M, bg="#2b2d31", highlightthickness=0)
    cv.grid(row=0, column=0, rowspan=2, padx=(8, 0), pady=8)

    # --- board outline
    def rrect(x0, y0, x1, y1, r, **kw):
        pts = [x0 + r, y0, x1 - r, y0, x1, y0, x1, y0 + r, x1, y1 - r, x1, y1,
               x1 - r, y1, x0 + r, y1, x0, y1, x0, y1 - r, x0, y0 + r, x0, y0]
        return cv.create_polygon(pts, smooth=True, **kw)

    rrect(X(0), Y(0), X(70), Y(82.5), 14, fill="#f4f4ef", outline="#b9b9b0", width=2)
    cv.create_line(X(1), Y(21), X(69), Y(21), fill="#9a9a90", dash=(4, 3))  # ST-LINK snap-off line
    cv.create_text(X(6), Y(3), text="ST-LINK/V2-1", anchor="nw", fill="#555", font=("Helvetica", 8))

    # mini-USB connector
    cv.create_rectangle(X(29), Y(-3), X(41), Y(6), fill="#c9ccd1", outline="#7d8288", width=2)
    cv.create_rectangle(X(31), Y(-2), X(39), Y(1), fill="#5f646b", outline="")
    cv.create_text(X(35), Y(8), text="USB", fill="#777", font=("Helvetica", 7))
    # ST-LINK MCU
    cv.create_rectangle(X(44), Y(9), X(52), Y(17), fill="#1d1d1f", outline="#444")
    # LD1 (COM) and LD3 (PWR)
    def small_led(x, y, color, label):
        cv.create_rectangle(X(x - 1.2), Y(y - 0.8), X(x + 1.2), Y(y + 0.8), fill=color, outline="#555")
        cv.create_text(X(x), Y(y + 2.4), text=label, fill="#555", font=("Helvetica", 7))
    small_led(22, 12, "#b03a2e" if sim.attached else "#6e4a45", "LD1 COM")
    small_led(60, 12, "#ff3b30", "LD3 PWR")

    # headers: morpho (2 rows each side) and Arduino
    def header(x, y, cols, rows, label=None):
        p = 2.54
        cv.create_rectangle(X(x - 0.3), Y(y - 0.3), X(x + cols * p + 0.3), Y(y + rows * p + 0.3),
                            fill="#151515", outline="")
        for c in range(cols):
            for r in range(rows):
                cx, cy = x + c * p + p / 2, y + r * p + p / 2
                cv.create_rectangle(X(cx - 0.45), Y(cy - 0.45), X(cx + 0.45), Y(cy + 0.45),
                                    fill="#d4af37", outline="")
        if label:
            cv.create_text(X(x + cols * p / 2), Y(y - 1.6), text=label, fill="#555", font=("Helvetica", 7))

    header(1.5, 23, 2, 19, "CN7")
    header(63.4, 23, 2, 19, "CN10")
    header(10, 36, 1, 8, "CN6")
    header(10, 59, 1, 6, "CN8")
    header(57.5, 26, 1, 10, "CN5")
    header(57.5, 54, 1, 8, "CN9")

    # MCU, rotated 45 degrees as on the real board
    cx, cy, h = 35, 55, 8.5
    cv.create_polygon(X(cx), Y(cy - h), X(cx + h), Y(cy), X(cx), Y(cy + h), X(cx - h), Y(cy),
                      fill="#1d1d1f", outline="#5a5a5a", width=2)
    cv.create_text(X(cx), Y(cy - 1.2), text="STM32", fill="#d0d0d0", font=("Helvetica", 9, "bold"))
    cv.create_text(X(cx), Y(cy + 1.8), text="F401RET6", fill="#a0a0a0", font=("Helvetica", 7))

    # B1 USER (blue) and B2 RESET (black)
    def push_button(x, y, cap, label):
        cv.create_rectangle(X(x - 3.2), Y(y - 3.2), X(x + 3.2), Y(y + 3.2), fill="#c0c0c0", outline="#777")
        tag = "btn_" + label.split()[0]
        cv.create_oval(X(x - 2.2), Y(y - 2.2), X(x + 2.2), Y(y + 2.2), fill=cap, outline="#222",
                       width=2, tags=(tag,))
        cv.create_text(X(x), Y(y + 5), text=label, fill="#444", font=("Helvetica", 8, "bold"))
        return tag

    b1 = push_button(22, 31, "#1e63d6", "B1 USER")
    b2 = push_button(48, 31, "#202020", "B2 RESET")

    # LD2: the user LED driven by the firmware
    lx, ly = 20, 45
    halo = cv.create_oval(X(lx - 3), Y(ly - 2.6), X(lx + 3), Y(ly + 2.6), fill="", outline="")
    led = cv.create_rectangle(X(lx - 1.6), Y(ly - 1.0), X(lx + 1.6), Y(ly + 1.0), fill="#1f3d1f", outline="#444")
    cv.create_text(X(lx), Y(ly + 4), text="LD2", fill="#444", font=("Helvetica", 8, "bold"))

    cv.create_text(X(35), Y(76), text="NUCLEO-F401RE", fill="#2c3e50", font=("Helvetica", 12, "bold"))
    cv.create_text(X(35), Y(79.5), text="simulated in Renode", fill="#888", font=("Helvetica", 8))

    # --- side panel
    style = ttk.Style()
    try:
        style.theme_use("clam")
    except tk.TclError:
        pass
    panel = tk.Frame(root, bg="#2b2d31")
    panel.grid(row=0, column=1, sticky="nsew", padx=10, pady=8)
    fg, dim = "#e6e6e6", "#9aa0a6"

    tk.Label(panel, text="Status", bg="#2b2d31", fg=fg, font=("Helvetica", 11, "bold")).pack(anchor="w")
    status = {k: tk.StringVar(value="-") for k in ("led", "time", "toggles", "period", "mode")}
    status["mode"].set("attached to running Renode" if sim.attached else "simulation started by this window")
    for key, title in (("mode", "Mode"), ("led", "LD2 (PA5)"), ("toggles", "LED changes"),
                       ("period", "Blink half-period"), ("time", "Simulated time")):
        row = tk.Frame(panel, bg="#2b2d31")
        row.pack(anchor="w", fill="x")
        tk.Label(row, text=title + ":", width=17, anchor="w", bg="#2b2d31", fg=dim).pack(side="left")
        tk.Label(row, textvariable=status[key], anchor="w", bg="#2b2d31", fg=fg).pack(side="left")

    btns = tk.Frame(panel, bg="#2b2d31")
    btns.pack(anchor="w", pady=(10, 4))
    paused = {"v": False}

    def press_b1(_e=None):
        cv.itemconfigure(b1, fill="#0d3c8c")
        sim.command("sysbus.gpioPortC.UserButton Press")

    def release_b1(_e=None):
        cv.itemconfigure(b1, fill="#1e63d6")
        sim.command("sysbus.gpioPortC.UserButton Release")

    def reset(_e=None):
        cv.itemconfigure(b2, fill="#555")
        root.after(150, lambda: cv.itemconfigure(b2, fill="#202020"))
        serial.insert("end", "\n--- reset ---\n")
        sim.command("machine Reset")

    def toggle_pause():
        paused["v"] = not paused["v"]
        sim.command("pause" if paused["v"] else "start")
        pause_btn.configure(text="Resume" if paused["v"] else "Pause")

    hold = ttk.Button(btns, text="Hold B1 (USER)")
    hold.bind("<ButtonPress-1>", press_b1)
    hold.bind("<ButtonRelease-1>", release_b1)
    hold.pack(side="left", padx=(0, 6))
    ttk.Button(btns, text="Reset (B2)", command=reset).pack(side="left", padx=(0, 6))
    pause_btn = ttk.Button(btns, text="Pause", command=toggle_pause)
    if not sim.attached:  # while debugging, GDB controls running/pausing
        pause_btn.pack(side="left")
    cv.tag_bind(b1, "<ButtonPress-1>", press_b1)
    cv.tag_bind(b1, "<ButtonRelease-1>", release_b1)
    cv.tag_bind(b2, "<ButtonPress-1>", reset)
    tk.Label(panel, text="Tip: you can also click the buttons on the board.",
             bg="#2b2d31", fg=dim, font=("Helvetica", 8)).pack(anchor="w")

    tk.Label(panel, text="Serial console (USART2, 9600 baud)", bg="#2b2d31", fg=fg,
             font=("Helvetica", 11, "bold")).pack(anchor="w", pady=(12, 2))
    serial = tk.Text(panel, width=46, height=18, bg="#111214", fg="#9cff9c", insertbackground="#9cff9c",
                     font=("Monospace", 9), relief="flat")
    serial.pack(fill="both", expand=True)
    serial.insert("end", "(printf output from the firmware appears here)\n")

    # --- event loop glue
    state = {"toggles": -1, "last": None, "periods": []}

    def set_led(on):
        cv.itemconfigure(led, fill="#3dff3d" if on else "#1f3d1f")
        cv.itemconfigure(halo, fill="#b8ffb0" if on else "", outline="#7dff70" if on else "")

    def pump():
        try:
            while True:
                ev = sim.events.get_nowait()
                if ev[0] == "led":
                    set_led(ev[1])
                    status["led"].set("ON" if ev[1] else "off")
                    state["toggles"] += 1
                    status["toggles"].set(str(max(0, state["toggles"])))
                    if state["last"] is not None and ev[2] is not None:
                        state["periods"] = (state["periods"] + [ev[2] - state["last"]])[-6:]
                        avg = sum(state["periods"]) / len(state["periods"])
                        status["period"].set("%.0f ms" % (avg * 1000))
                    state["last"] = ev[2]
                elif ev[0] == "uart":
                    serial.insert("end", ev[1])
                    serial.see("end")
                elif ev[0] == "time":
                    status["time"].set("%.1f s" % ev[1])
                elif ev[0] == "closed":
                    status["mode"].set("Renode stopped")
        except queue.Empty:
            pass
        root.after(30, pump)

    def on_close():
        sim.close()
        root.destroy()

    root.protocol("WM_DELETE_WINDOW", on_close)
    root.after(30, pump)

    if snapshot:  # used for automated checks: save the board drawing and exit
        root.withdraw()

        def snap():
            if cv.itemcget(led, "fill") != "#3dff3d":  # wait until LD2 is lit
                root.after(20, snap)
                return
            cv.postscript(file=snapshot, colormode="color",
                          width=int(float(cv["width"])), height=int(float(cv["height"])))
            on_close()
        root.after(2500, snap)

    root.mainloop()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--attach", nargs="?", const=1234, type=int, metavar="PORT",
                    help="attach to a running Renode monitor (default port 1234, used by `pio debug`)")
    ap.add_argument("--elf", default=DEFAULT_ELF, help="firmware to run (default: the PlatformIO build)")
    ap.add_argument("--selftest", type=float, metavar="SECONDS",
                    help="no window: run for SECONDS, print LED changes and serial output")
    ap.add_argument("--snapshot", metavar="FILE.ps", help=argparse.SUPPRESS)
    args = ap.parse_args()

    if args.selftest:
        sys.exit(selftest(args.selftest, args.attach, os.path.abspath(args.elf)))
    run_window(args.attach, os.path.abspath(args.elf), args.snapshot)


if __name__ == "__main__":
    main()
