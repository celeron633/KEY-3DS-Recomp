"""Create a standalone Windows setup executable without any cartridge-derived data."""
from pathlib import Path
import subprocess
import sys
import venv

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from generate import build_tools


def main():
    subprocess.run([sys.executable, ROOT / "scripts/build.py", "host"], check=True)
    build_tools()
    env = ROOT / "build/tools/installer-env"
    python = env / "Scripts/python.exe"
    if not python.exists():
        venv.create(env, with_pip=True)
    subprocess.run([python, "-m", "pip", "install", "--disable-pip-version-check",
                    "PySide6-Essentials==6.12.1", "PyInstaller==6.22.3"], check=True)
    subprocess.run([python, "-m", "PyInstaller", "--noconfirm", "--workpath", ROOT / "build/installer",
                    "--distpath", ROOT / "build/package", ROOT / "tools/installer/setup.spec"], cwd=ROOT, check=True)
    subprocess.run([python, ROOT / "tools/installer/verify.py", ROOT / "build/package/KEY-3DS-Setup.exe"],
                   check=True)


if __name__ == "__main__":
    main()
