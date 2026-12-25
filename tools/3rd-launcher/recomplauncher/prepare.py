"""RecompLauncher Easy Setup. Build only the module, leaving the player's ROM in place."""
import argparse
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from pipeline import CartridgeError, build_module, check_modules, inspect_rom
from target import native


def progress(percent, message):
    print(f"progress {percent / 100:.2f} {message}", flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("rom", type=Path)
    parser.add_argument("data", type=Path)
    args = parser.parse_args()
    progress(1, "Checking decrypted US BE4E cartridge")
    try:
        inspect_rom(args.rom)
    except (OSError, ValueError) as error:
        sys.exit(f"wrong-input game {error}")

    issue = native.tool_issue("module")
    if issue:
        sys.exit("Missing build tools: " + " ".join(issue))
    out = Path(sys.executable if getattr(sys, "frozen", False) else __file__).parent
    check_modules(out)
    tools = args.data / "cache" / "tools"
    tools.mkdir(parents=True, exist_ok=True)
    # The launcher cleans its scratch directory even after cancellation.
    scratch = None if os.environ.get("RECOMPLAUNCHER") == "1" else tools.parent
    with TemporaryDirectory(dir=scratch) as temp:
        work = Path(temp)
        module = build_module(args.rom, work, tools, progress, print)
        check_modules(out)
        target = out / native.MODULE
        target.parent.mkdir(exist_ok=True)
        module.replace(target)
    progress(100, "Game module ready")


if __name__ == "__main__":
    sys.stdout.reconfigure(line_buffering=True)
    try:
        main()
    except CartridgeError as error:
        sys.exit(f"wrong-input game {error}")
    except (OSError, ValueError, RuntimeError) as error:
        sys.exit(str(error))
