"""Build the Rust tools and run ctrx and recomp for the supported BE4E dump."""
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "build/tools"
GAME = ROOT / "local/game"
CODE_HASH = "243c7af060fedc05ce78142cab127cef71d9d9c4ee9748f22362dd1a2e6af9aa"


def build_tools():
    env = os.environ.copy()
    cargo = shutil.which("cargo")
    if not cargo:
        probe = ROOT / "local/probe"
        rust = probe / "rustup/toolchains/stable-x86_64-pc-windows-msvc/bin"
        cargo = rust / "cargo.exe"
        if not cargo.is_file():
            raise SystemExit("Install Rust with the x64 MSVC toolchain and Cargo.")
        env["PATH"] = str(rust) + os.pathsep + env["PATH"]
        env["CARGO_HOME"] = str(probe / "cargo")
    subprocess.run([cargo, "build", "--release", "--locked", "--target-dir", TOOLS],
                   cwd=ROOT, env=env, check=True)


def emit(rom: Path, dest: Path):
    extracted = dest / "extracted"
    subprocess.run([TOOLS / "release/ctrx.exe", "--code-only", rom, extracted], check=True)
    if sha256((extracted / "code.bin").read_bytes()).hexdigest() != CODE_HASH:
        raise SystemExit("Expected BE4E USA without updates. Stopping before recompilation.")
    subprocess.run([TOOLS / "release/recomp.exe", "emit", extracted, dest / "generated"], check=True)


def hashes(directory: Path) -> dict:
    return {p.name: sha256(p.read_bytes()).digest() for p in directory.iterdir()
            if p.suffix in {".c", ".h"}}


def generate(rom: Path, verify: bool = False):
    if verify and not (GAME / "generated/lookup.c").is_file():
        raise SystemExit("No generated baseline. Run python scripts/build.py generate --rom PATH first.")
    build_tools()
    if verify:
        with tempfile.TemporaryDirectory(dir=ROOT / "build") as temp:
            emit(rom, Path(temp))
            baseline = hashes(GAME / "generated")
            if not baseline or hashes(Path(temp) / "generated") != baseline:
                raise SystemExit("Generated files differ from the local baseline")
            print(f"Verified {len(baseline)} generated files against the local baseline.")
    else:
        emit(rom, GAME)
        default = ROOT / "build/bin/rom.path"
        default.parent.mkdir(parents=True, exist_ok=True)
        default.write_text(str(rom), encoding="utf-8")


if __name__ == "__main__":
    import argparse
    from cartridge import cartridge
    from windows import msvc

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", required=True, type=cartridge)
    parser.add_argument("--verify", action="store_true", help="Compare with the existing C and headers")
    args = parser.parse_args()
    msvc.configure()
    generate(args.rom, verify=args.verify)
