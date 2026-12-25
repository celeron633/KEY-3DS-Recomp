"""Build the Rust tools and run ctrx and recomp for the supported BE4E dump."""
from hashlib import sha256
from pathlib import Path
import subprocess
import tempfile

from bootstrap import BIN, LINUX, LINUX_BUILD, ROOT, TOOLS, prepare

GAME = LINUX_BUILD / "game" if LINUX else ROOT / "build/game"
TARGET = LINUX_BUILD / "tools" if LINUX else TOOLS
EXE = "" if LINUX else ".exe"
CODE_HASH = "243c7af060fedc05ce78142cab127cef71d9d9c4ee9748f22362dd1a2e6af9aa"


def build_tools():
    if LINUX:
        subprocess.run(["cargo", "build", "--release", "--locked", "--target-dir", TARGET], cwd=ROOT, check=True)
        return
    prepare("rust")
    subprocess.run([TOOLS / "rust/bin/cargo.exe", "build", "--release", "--frozen", "--target-dir", TOOLS],
                   cwd=ROOT, check=True)


def emit(rom: Path, dest: Path):
    extracted = dest / "extracted"
    subprocess.run([TARGET / f"release/ctrx{EXE}", "--code-only", rom, extracted], check=True)
    if sha256((extracted / "code.bin").read_bytes()).hexdigest() != CODE_HASH:
        raise SystemExit("Expected BE4E USA without updates. Stopping before recompilation.")
    subprocess.run([TARGET / f"release/recomp{EXE}", "emit", extracted, dest / "generated"], check=True)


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
        default = BIN / "rom.path"
        default.parent.mkdir(parents=True, exist_ok=True)
        default.write_text(str(rom), encoding="utf-8")


if __name__ == "__main__":
    import argparse
    from cartridge import cartridge

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", required=True, type=cartridge)
    parser.add_argument("--verify", action="store_true", help="Compare with the existing C and headers")
    args = parser.parse_args()
    generate(args.rom, verify=args.verify)
