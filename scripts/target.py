"""Shared build layout and selection of the native platform."""
from pathlib import Path
import sys

if sys.platform == "win32":
    from windows import toolchain as native
elif sys.platform == "linux":
    from linux import toolchain as native
else:
    raise SystemExit(f"Unsupported platform: {sys.platform}")

ROOT = Path(sys._MEIPASS) if getattr(sys, "frozen", False) else Path(__file__).resolve().parents[1]
TOOLS = ROOT / "build/tools"
OUTPUT = ROOT / native.OUTPUT
BIN = OUTPUT / "bin"
BUILD = OUTPUT / native.BUILD
GAME = OUTPUT / "game"
TARGET = OUTPUT / "tools"
CTR = TARGET / ("release/ctrx" + native.EXE)
RECOMP = TARGET / ("release/recomp" + native.EXE)
SETUP = ROOT / "build/package" / ("KEY-3DS-Setup" + native.EXE)


def check_tools(action):
    issue = native.tool_issue(action)
    if issue:
        details, command = issue
        hint = f"\nDebian / Ubuntu: {command}" if command else ""
        raise SystemExit(f"Build requirements: {details}{hint}")
