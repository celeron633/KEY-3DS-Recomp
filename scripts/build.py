"""Build KEY-3DS on Windows x64 from a decrypted BE4E cartridge."""
import argparse
from pathlib import Path
import subprocess
import sys

from cartridge import cartridge
from generate import GAME, generate
from package import package
from windows import msvc

ROOT = Path(__file__).resolve().parents[1]


def compile_target(project: str, target: str, jobs: int):
    build = ROOT / "build" / project
    subprocess.run([
        "cmake", "-S", ROOT, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        f"-DKEY3DS_GENERATED_DIR={GAME / 'generated'}",
        "-DKEY_BUILD_HOST=" + ("ON" if project == "host" else "OFF"),
        "-DKEY_BUILD_MODULE=" + ("ON" if project == "module" else "OFF"),
    ], check=True)
    subprocess.run(["cmake", "--build", build, "--target", target, "-j", str(jobs)], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", nargs="?", default="all",
                        choices=["all", "generate", "verify", "module", "host", "check", "package"],
                        help="Default: all. Use host, module or check for incremental work without a dump.")
    parser.add_argument("--rom", type=cartridge, help="Path to your decrypted USA .cci or .3ds file")
    args = parser.parse_args()
    action = args.action
    needs_rom = action in ("all", "generate", "verify", "package")
    if needs_rom and not args.rom:
        parser.error(f"{action} requires --rom PATH")
    if not needs_rom and args.rom:
        parser.error(f"{action} does not use --rom")

    msvc.configure()
    if needs_rom:
        generate(args.rom, verify=action == "verify")
    if action in ("all", "module", "package"):
        compile_target("module", "be4e", 6)
    if action in ("all", "host", "check", "package"):
        subprocess.run([sys.executable, ROOT / "scripts/sdk.py"], check=True)
        compile_target("host", "key3ds", 5)
    if action in ("check", "package"):
        targets = ["check_fallback"]
        if action == "check":
            targets.extend(["check_texture", "check_osd", "check_dsp_frames", "check_file_io", "check_save_store"])
        subprocess.run(["cmake", "--build", ROOT / "build/host", "--target", *targets, "-j", "5"], check=True)
    if action == "package":
        package(args.rom)


if __name__ == "__main__":
    try:
        main()
    except FileNotFoundError as error:
        raise SystemExit(f"Required file or tool not found: {error.filename}") from error
    except subprocess.CalledProcessError as error:
        raise SystemExit(error.returncode) from error
