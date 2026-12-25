"""Build KEY-3DS on Windows or Linux x64 from a decrypted BE4E cartridge."""
import argparse
import subprocess
import sys

from bootstrap import prepare
from target import BUILD, GAME, ROOT, TOOLS, check_tools, native
from cartridge import cartridge
from generate import generate
from package import package


def configure_command(project, build, tools=TOOLS, generated=GAME / "generated"):
    return native.configure(tools, BUILD, project) + [
        "-S", ROOT, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        f"-DKEY3DS_GENERATED_DIR={generated}",
        "-DKEY_BUILD_HOST=" + ("ON" if project == "host" else "OFF"),
        "-DKEY_BUILD_MODULE=" + ("ON" if project == "module" else "OFF"),
    ]


def compile_target(project: str, target: str, jobs: int):
    build = BUILD / project
    command = configure_command(project, build)
    env = native.environment(TOOLS)
    subprocess.run(command, env=env, check=True)
    subprocess.run([command[0], "--build", build, "--target", target, "-j", str(jobs)], env=env, check=True)
    return command[0]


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

    check_tools(action)
    if action == "installer":
        subprocess.run([sys.executable, ROOT / "tools/installer/freeze.py"], check=True)
        return
    if needs_rom:
        generate(args.rom, verify=action == "verify")
    if action not in ("generate", "verify"):
        dependencies = native.NATIVE if action == "module" else native.NATIVE + native.HOST
        prepare(*dependencies)
    if action in ("all", "module", "package"):
        compile_target("module", "be4e", 6)
    if action in ("all", "host", "check", "package"):
        native.prepare_host(TOOLS, BUILD)
        cmake = compile_target("host", "key3ds", 5)
    if action in ("check", "package"):
        targets = ["check_fallback"]
        if action == "check":
            targets.extend(["check_alias", "check_texture", "check_osd", "check_dsp_frames", "check_file_io", "check_save_store"])
        subprocess.run([cmake, "--build", BUILD / "host", "--target", *targets, "-j", "5"],
                       env=native.environment(TOOLS), check=True)
    if action == "package":
        package(args.rom)


if __name__ == "__main__":
    try:
        main()
    except FileNotFoundError as error:
        raise SystemExit(f"Required file or tool not found: {error.filename}") from error
    except subprocess.CalledProcessError as error:
        raise SystemExit(error.returncode) from error
