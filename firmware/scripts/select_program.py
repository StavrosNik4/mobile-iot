"""
PlatformIO pre-build script: picks which program in src/ gets compiled.

Every folder src/<name>/ that has a main.cpp is a program (src/blink/, src/ultrasonic/, ...).
Exactly one is built, together with src/common/ (code shared by all programs, if it exists).

The program is chosen by, in order:
  1. the PROGRAM environment variable   (./flash.sh <name> sets it; or PROGRAM=blink pio run)
  2. custom_program in platformio.ini   (the default, also what VS Code's buttons build)

Switching with PROGRAM only recompiles the program's own files, so it takes seconds.
Changing custom_program edits platformio.ini, which makes PlatformIO redo a full build once.
"""

import os
import sys

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

src_dir = env.subst("$PROJECT_SRC_DIR")  # noqa: F821
programs = sorted(
    d for d in os.listdir(src_dir)
    if d != "common" and os.path.isfile(os.path.join(src_dir, d, "main.cpp"))
)

program = os.environ.get("PROGRAM") or env.GetProjectOption("custom_program", "")  # noqa: F821
source = "PROGRAM" if os.environ.get("PROGRAM") else "custom_program in platformio.ini"

if program not in programs:
    sys.stderr.write(
        "\n*** Unknown program '%s' (from %s).\n*** Programs in src/: %s\n\n"
        % (program, source, ", ".join(programs) or "(none)")
    )
    env.Exit(1)  # noqa: F821

print("Program: %s  (src/%s/, chosen by %s)" % (program, program, source))
env.Replace(SRC_FILTER=["+<%s/>" % program, "+<common/>"])  # noqa: F821
