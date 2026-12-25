"""Stage a public release from an explicit list. Never include a private package or user data."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "scripts"))
from package import runtime_files
from target import OUTPUT, ROOT, SETUP, native


def stage(folder):
    helper = SETUP.with_name("KEY-3DS-RecompLauncher" + native.EXE)
    subprocess.run([OUTPUT / native.VENV, "-m", "PyInstaller", "--noconfirm",
                    "--workpath", OUTPUT / "prepare", "--distpath", SETUP.parent,
                    ROOT / "tools/installer/setup.spec", "--", "--prepare"], cwd=ROOT, check=True)
    # Check the frozen entry point and wrong-input protocol without using a cartridge.
    result = subprocess.run([helper, folder / "missing.cci", folder], capture_output=True, timeout=60)
    if not result.returncode or b"wrong-input game " not in result.stderr:
        raise SystemExit(f"Unexpected preparation result: {result}")

    profile = json.loads((HERE / "recomplauncher.json").read_text(encoding="utf-8"))
    profile["prepare"]["done"] = ["{install}/" + native.MODULE]
    files = runtime_files()
    del files["README.txt"]  # Instructions for the private package assume a bundled ROM.
    files.update({helper.name: helper, SETUP.name: SETUP})
    for name, path in files.items():
        if not path.stat().st_size:
            raise SystemExit(f"Empty release file: {path}")
        shutil.copy(path, folder / name)
    (folder / "recomplauncher.json").write_text(json.dumps(profile, indent=4, ensure_ascii=False) + "\n",
                                              encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Run after python scripts/build.py installer")
    parser.add_argument("--stage", type=Path, help="Create a new directory for CI packaging")
    args = parser.parse_args()
    if args.stage:
        args.stage.mkdir()
        stage(args.stage)
    else:
        with TemporaryDirectory(dir=SETUP.parent) as temp:
            stage(Path(temp))
            suffix, fmt = ("win64", "zip") if native.EXE else ("linux-x86_64", "gztar")
            print(shutil.make_archive(str(SETUP.parent / f"KEY-3DS-Setup-{suffix}"), fmt, temp))
