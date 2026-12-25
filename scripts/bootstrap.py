"""Prepare the project-local Windows and Linux x64 build dependencies."""
from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
from tempfile import TemporaryDirectory
from urllib.request import urlopen
from zipfile import ZipFile

ROOT = Path(sys._MEIPASS) if getattr(sys, "frozen", False) else Path(__file__).resolve().parents[1]
TOOLS = ROOT / "build/tools"
LINUX = sys.platform == "linux"
LINUX_BUILD = ROOT / "build/linux"
BIN = (LINUX_BUILD if LINUX else ROOT / "build") / "bin"
PACKAGES = json.loads((ROOT / "scripts/packages.json").read_text(encoding="utf-8"))
RUST = ("rustc", "rust-std", "rust-mingw", "cargo")
NATIVE = () if LINUX else ("llvm-mingw", "cmake", "ninja")
HOST = ("sdl3-src" if LINUX else "sdl3", "imgui", "json")


def unpack(name: str, stage: Path, log, downloaded) -> Path:
    package = PACKAGES[name]
    log(f"Downloading {package['url']}")
    archive = stage / "download"
    digest = sha256()
    with urlopen(package["url"], timeout=120) as response, archive.open("wb") as output:
        while block := response.read(1024 * 1024):
            digest.update(block)
            output.write(block)
            if downloaded:
                downloaded(name, output.tell())
    if digest.hexdigest() != package["sha256"]:
        raise SystemExit(f"SHA-256 mismatch for {name}. Retry the download.")
    dest = stage / name
    if package["url"].endswith(".zip"):
        with ZipFile(archive) as z:
            z.extractall(dest)
    else:
        with tarfile.open(archive) as tar:
            tar.extractall(dest, filter="data")
    archive.unlink()
    if name == "ninja":
        return dest
    root, = dest.iterdir()
    return root


def install(name: str, tools: Path = TOOLS, log=print, downloaded=None):
    components = RUST if name == "rust" else (name,)
    stamp = "\n".join(PACKAGES[key]["sha256"] for key in components)
    directory = tools / name
    marker = directory / ".installed"
    if directory.exists():
        if marker.is_file() and marker.read_text() == stamp:
            return
        raise SystemExit(f"Incomplete or outdated dependency. Move {directory} aside and retry.")
    log(f"Preparing {name}")
    with TemporaryDirectory(dir=tools) as temp:
        stage = Path(temp)
        if name == "rust":
            # Overlay the four official GNU component trees into one relocatable sysroot.
            tree = stage / "sysroot"
            for key in components:
                root = unpack(key, stage, log, downloaded)
                component = (root / "components").read_text().strip()
                shutil.copytree(root / component, tree, dirs_exist_ok=True)
        else:
            tree = unpack(name, stage, log, downloaded)
        (tree / ".installed").write_text(stamp)
        tree.rename(directory)


def prepare(*names: str):
    if sys.version_info < (3, 12):
        raise SystemExit("Use Python 3.12 or newer to prepare build dependencies.")
    TOOLS.mkdir(parents=True, exist_ok=True)
    for name in names:
        try:
            install(name)
        except OSError as error:
            raise SystemExit(f"Could not prepare {name}: {error}") from error
    if "llvm-mingw" in names:
        bins = [TOOLS / "cmake/bin", TOOLS / "ninja", TOOLS / "llvm-mingw/bin"]
        os.environ["PATH"] = os.pathsep.join([*map(str, bins), os.environ["PATH"]])
    if "rust" in names:
        # Use Rust's matching bundled GCC even when LLVM-MinGW's gcc wrapper is on PATH.
        os.environ["CARGO_ENCODED_RUSTFLAGS"] = "-Clink-self-contained=yes"
        os.environ["CARGO_HOME"] = str(TOOLS / "cargo-home")
        os.environ["RUSTC"] = str(TOOLS / "rust/bin/rustc.exe")
        subprocess.run([TOOLS / "rust/bin/cargo.exe", "fetch", "--locked"], cwd=ROOT, check=True)


if __name__ == "__main__":
    prepare(*NATIVE, *HOST)
    if not LINUX:
        prepare("rust")
    print(f"Build dependencies ready in {TOOLS}")
