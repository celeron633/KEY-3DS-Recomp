"""Launch the local build, forwarding optional game arguments."""
from pathlib import Path
import subprocess
import sys

if __name__ == "__main__":
    exe = Path(__file__).resolve().parent / ("build/linux/bin/KEY-3DS" if sys.platform == "linux" else "build/bin/KEY-3DS.exe")
    raise SystemExit(subprocess.call([exe, *sys.argv[1:]]))
