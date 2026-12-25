"""Create a standalone setup executable without any cartridge-derived data."""
from pathlib import Path
import subprocess
import sys
import venv

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from generate import build_tools
from target import OUTPUT, SETUP, native


def main():
    subprocess.run([sys.executable, ROOT / "scripts/build.py", "host"], check=True)
    build_tools()
    python = OUTPUT / native.VENV
    if not python.exists():
        venv.create(python.parents[1], with_pip=True)
    subprocess.run([python, "-m", "pip", "install", "--disable-pip-version-check",
                    "PySide6-Essentials==6.12.1", "PyInstaller==6.22.3"], check=True)
    subprocess.run([python, "-m", "PyInstaller", "--noconfirm", "--workpath", OUTPUT / "installer",
                    "--distpath", ROOT / "build/package", ROOT / "tools/installer/setup.spec"], cwd=ROOT, check=True)
    subprocess.run([python, ROOT / "tools/installer/verify.py", SETUP],
                   check=True)


if __name__ == "__main__":
    main()
