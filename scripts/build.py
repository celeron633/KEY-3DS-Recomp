"""Build KEY-3DS on Windows or Linux x64 from a decrypted BE4E cartridge."""
import argparse
import subprocess
import sys

from bootstrap import HOST, LINUX, LINUX_BUILD, NATIVE, ROOT, TOOLS, prepare
from cartridge import cartridge
from generate import GAME, generate
from package import package

BUILD = LINUX_BUILD if LINUX else ROOT / "build/llvm"
CMAKE = "cmake" if LINUX else TOOLS / "cmake/bin/cmake.exe"


def configure_command(project, build, tools=TOOLS, generated=GAME / "generated"):
    command = [CMAKE if LINUX else tools / "cmake/bin/cmake.exe", "-S", ROOT, "-B", build,
               "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"]
    if LINUX:
        command.extend(["-DCMAKE_C_COMPILER=clang", "-DCMAKE_CXX_COMPILER=clang++"])
        if project == "host":
            command.append(f"-DCMAKE_PREFIX_PATH={BUILD / 'sdl-install'}")
    else:
        prefix = (tools / "llvm-mingw/bin/x86_64-w64-mingw32-").as_posix()
        command.extend([f"-DCMAKE_C_COMPILER={prefix}clang.exe", f"-DCMAKE_CXX_COMPILER={prefix}clang++.exe",
                        f"-DCMAKE_RC_COMPILER={prefix}windres.exe",
                        f"-DCMAKE_MAKE_PROGRAM:FILEPATH={tools / 'ninja/ninja.exe'}"])
    return command + [
        f"-DKEY3DS_GENERATED_DIR={generated}",
        "-DKEY_BUILD_HOST=" + ("ON" if project == "host" else "OFF"),
        "-DKEY_BUILD_MODULE=" + ("ON" if project == "module" else "OFF"),
    ]


def build_sdl():
    build = BUILD / "sdl"
    if not (build / "build.ninja").is_file():
        subprocess.run([CMAKE, "-S", TOOLS / "sdl3-src", "-B", build, "-G", "Ninja",
                        "-DCMAKE_BUILD_TYPE=Release", "-DSDL_TEST_LIBRARY=OFF", "-DSDL_EXAMPLES=OFF",
                        f"-DCMAKE_INSTALL_PREFIX={BUILD / 'sdl-install'}"], check=True)
    subprocess.run([CMAKE, "--build", build, "-j", "6"], check=True)
    subprocess.run([CMAKE, "--install", build], check=True, stdout=subprocess.DEVNULL)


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
    if LINUX and action in ("package", "installer"):
        parser.error("Packaging and the installer are Windows-only.")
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
        if LINUX:
            build_sdl()
        compile_target("host", "key3ds", 5)
    if action in ("check", "package"):
        targets = ["check_fallback"]
        if action == "check":
            targets.extend(["check_alias", "check_texture", "check_osd", "check_dsp_frames", "check_file_io", "check_save_store"])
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
