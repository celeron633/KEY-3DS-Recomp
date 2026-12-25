"""System toolchain for Linux x86_64."""
import os
import platform
import re
import shutil
import subprocess
import sys

LABEL = "Linux x86_64"
OUTPUT = "build/linux"
BUILD = "."
EXE = ""
APP = "KEY-3DS"
MODULE = "modules/be4e.so"
NATIVE = ()
HOST = ("sdl3-src", "imgui", "json")
VENV = "installer-env/bin/python"
COMPILER = "Clang"


def tool_issue(action):
    if action == "package":
        return "Portable ZIP packaging is Windows-only.", ""
    if platform.machine() != "x86_64":
        return "Linux x86_64", ""
    required = {}
    if action not in ("generate", "verify"):
        required.update({"clang": "clang", "cmake": "cmake", "ninja": "ninja-build", "ld": "build-essential"})
    if action in ("all", "installer", "generate", "verify"):
        required.update({"rustc": "rustc", "cargo": "cargo"})
    if action in ("all", "installer", "host", "check"):
        required.update({"clang++": "clang", "pkg-config": "pkg-config"})
    missing = [tool for tool in required if not shutil.which(tool)]
    if missing:
        packages = sorted({required[tool] for tool in missing})
        return ", ".join(missing), "sudo apt install " + " ".join(packages)
    for tool, required_version in (("cmake", (3, 24)), ("rustc", (1, 88))):
        if tool not in required:
            continue
        try:
            version = subprocess.check_output([tool, "--version"], text=True, env=environment(None),
                                              stderr=subprocess.STDOUT, timeout=5)
        except (OSError, subprocess.SubprocessError):
            return f"{tool} --version", ""
        match = re.search(r"(\d+)\.(\d+)", version)
        if not match or tuple(map(int, match.groups())) < required_version:
            return f"{tool} >= {required_version[0]}.{required_version[1]}", ""
    return None


def configure(tools, build, project):
    command = ["cmake", "-DCMAKE_C_COMPILER=clang"]
    if project == "host":
        command.extend(["-DCMAKE_CXX_COMPILER=clang++", f"-DCMAKE_PREFIX_PATH={build / 'sdl-install'}"])
    return command


def environment(tools):
    env = os.environ.copy()
    if getattr(sys, "frozen", False):
        # Do not leak PyInstaller's loader paths into the compiler or game.
        original = env.pop("LD_LIBRARY_PATH_ORIG", None)
        if original:
            env["LD_LIBRARY_PATH"] = original
        else:
            env.pop("LD_LIBRARY_PATH", None)
        for key in ("QT_PLUGIN_PATH", "QML2_IMPORT_PATH"):
            env.pop(key, None)
    return env


def prepare_host(tools, build):
    sdl = build / "sdl"
    if not (sdl / "build.ninja").is_file():
        subprocess.run(["cmake", "-S", tools / "sdl3-src", "-B", sdl, "-G", "Ninja",
                        "-DCMAKE_BUILD_TYPE=Release", "-DSDL_TEST_LIBRARY=OFF", "-DSDL_EXAMPLES=OFF",
                        f"-DCMAKE_INSTALL_PREFIX={build / 'sdl-install'}"], check=True)
    subprocess.run(["cmake", "--build", sdl, "-j", "6"], check=True)
    subprocess.run(["cmake", "--install", sdl], check=True, stdout=subprocess.DEVNULL)


def runtime_files(root, binary):
    return {"libSDL3.so.0": binary / "libSDL3.so.0", "SDL3-LICENSE.txt": binary / "SDL3-LICENSE.txt",
            "README.txt": root / "scripts/linux/portable/README.txt"}


def cargo(install, tools):
    return "cargo", None, "--locked"
