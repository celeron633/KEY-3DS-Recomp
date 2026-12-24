"""Build KEY-3DS on Windows x64 from a decrypted BE4E cartridge."""
import argparse
import subprocess
import sys

from bootstrap import HOST, NATIVE, ROOT, TOOLS, prepare
from cartridge import cartridge
from generate import GAME, generate
from package import package

BUILD = ROOT / "build/llvm"
CMAKE = TOOLS / "cmake/bin/cmake.exe"


def configure_command(project, build, tools=TOOLS, generated=GAME / "generated"):
    prefix = (tools / "llvm-mingw/bin/x86_64-w64-mingw32-").as_posix()
    return [
        tools / "cmake/bin/cmake.exe", "-S", ROOT, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_C_COMPILER={prefix}clang.exe", f"-DCMAKE_CXX_COMPILER={prefix}clang++.exe",
        f"-DCMAKE_RC_COMPILER={prefix}windres.exe", f"-DCMAKE_MAKE_PROGRAM:FILEPATH={tools / 'ninja/ninja.exe'}",
        f"-DKEY3DS_GENERATED_DIR={generated}",
        "-DKEY_BUILD_HOST=" + ("ON" if project == "host" else "OFF"),
        "-DKEY_BUILD_MODULE=" + ("ON" if project == "module" else "OFF"),
    ]


def compile_target(project: str, target: str, jobs: int):
    build = BUILD / project
    subprocess.run(configure_command(project, build), check=True)
    subprocess.run([CMAKE, "--build", build, "--target", target, "-j", str(jobs)], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", nargs="?", default="all",
                        choices=["all", "generate", "verify", "module", "host", "check", "package", "installer"],
                        help="Default: all. Use host, module or check for incremental work without a dump.")
    parser.add_argument("--rom", type=cartridge, help="Path to your decrypted USA .cci or .3ds file")
    args = parser.parse_args()
    action = args.action
    needs_rom = action in ("all", "generate", "verify", "package")
    if needs_rom and not args.rom:
        parser.error(f"{action} requires --rom PATH")
    if not needs_rom and args.rom:
        parser.error(f"{action} does not use --rom")

    if action == "installer":
        subprocess.run([sys.executable, ROOT / "tools/installer/freeze.py"], check=True)
        return
    if needs_rom:
        generate(args.rom, verify=action == "verify")
    if action not in ("generate", "verify"):
        dependencies = NATIVE if action == "module" else NATIVE + HOST
        prepare(*dependencies)
    if action in ("all", "module", "package"):
        compile_target("module", "be4e", 6)
    if action in ("all", "host", "check", "package"):
        compile_target("host", "key3ds", 5)
    if action in ("check", "package"):
        targets = ["check_fallback"]
        if action == "check":
            targets.extend(["check_texture", "check_osd", "check_dsp_frames", "check_file_io", "check_save_store"])
        subprocess.run([CMAKE, "--build", BUILD / "host", "--target", *targets, "-j", "5"], check=True)
    if action == "package":
        package(args.rom)


if __name__ == "__main__":
    try:
        main()
    except FileNotFoundError as error:
        raise SystemExit(f"Required file or tool not found: {error.filename}") from error
    except subprocess.CalledProcessError as error:
        raise SystemExit(error.returncode) from error
