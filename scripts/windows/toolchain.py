"""LLVM-MinGW and Rust GNU for Windows x64."""
import os
import subprocess

LABEL = "Windows x64"
OUTPUT = "build"
BUILD = "llvm"
EXE = ".exe"
APP = "KEY-3DS.exe"
MODULE = "modules/be4e.dll"
NATIVE = ("llvm-mingw", "cmake", "ninja")
HOST = ("sdl3", "imgui", "json")
RUST = ("rustc", "rust-std", "rust-mingw", "cargo")
VENV = "tools/installer-env/Scripts/python.exe"
COMPILER = "LLVM-MinGW"


def configure(tools, build, project):
    prefix = (tools / "llvm-mingw/bin/x86_64-w64-mingw32-").as_posix()
    return [tools / "cmake/bin/cmake.exe", f"-DCMAKE_C_COMPILER={prefix}clang.exe",
            f"-DCMAKE_CXX_COMPILER={prefix}clang++.exe", f"-DCMAKE_RC_COMPILER={prefix}windres.exe",
            f"-DCMAKE_MAKE_PROGRAM:FILEPATH={tools / 'ninja/ninja.exe'}"]


def environment(tools):
    if not tools:
        return os.environ.copy()
    bins = [tools / "cmake/bin", tools / "ninja", tools / "llvm-mingw/bin"]
    return dict(os.environ, PATH=os.pathsep.join([*map(str, bins), os.environ.get("PATH", "")]))


def tool_issue(action):
    return None


def prepare_host(tools, build):
    pass


def runtime_files(root, binary):
    files = {name: binary / name for name in ("SDL3.dll", "LLVM-LICENSE.txt", "SDL3-LICENSE.txt")}
    files["README.txt"] = root / "scripts/windows/portable/README.txt"
    return files


def cargo(install, tools):
    tools.mkdir(parents=True, exist_ok=True)
    install("rust", tools)
    cargo = tools / "rust/bin/cargo.exe"
    # Keep Rust on its bundled GCC even if LLVM-MinGW is on PATH.
    env = dict(os.environ, CARGO_ENCODED_RUSTFLAGS="-Clink-self-contained=yes",
               CARGO_HOME=str(tools / "cargo-home"), RUSTC=str(tools / "rust/bin/rustc.exe"))
    subprocess.run([cargo, "fetch", "--locked"], cwd=tools.parents[1], env=env, check=True)
    return cargo, env, "--frozen"
