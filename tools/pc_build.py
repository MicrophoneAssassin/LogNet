"""PlatformIO pre-script for PC builds: find the compiler, link statically.

A stray quote anywhere in the Windows PATH hides every folder after it from
cmd.exe, which PlatformIO uses to start the compiler. Quotes are never part of
a folder name, so dropping them is safe. Only this build is affected.
"""

import os
import shutil
import sys

Import("env")  # noqa: F821 - provided by PlatformIO

path = os.environ["PATH"].replace('"', "")
os.environ["PATH"] = path
env["ENV"]["PATH"] = path  # noqa: F821

if not shutil.which("g++"):
    print("No C++ compiler (g++) on PATH. Open a new terminal, or see README.md.")
    env.Exit(1)  # noqa: F821

# PlatformIO drops "-static" from build_flags. Without it the Windows programs
# would need the compiler's DLLs on PATH to run. macOS can't link fully static.
if sys.platform == "win32":
    env.Append(LINKFLAGS=["-static"])  # noqa: F821
