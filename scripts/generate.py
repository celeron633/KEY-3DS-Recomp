"""Run ctrx and recomp for the supported BE4E dump."""
import argparse
from hashlib import sha256
from pathlib import Path
import subprocess
import tempfile

from cartridge import cartridge

root = Path(__file__).resolve().parents[1]
local = root / "local"
tools = root / "build/tools/release"
code_hash = "243c7af060fedc05ce78142cab127cef71d9d9c4ee9748f22362dd1a2e6af9aa"


def generate(dest: Path) -> None:
    extracted = dest / "extracted"
    subprocess.run([tools / "ctrx.exe", "--code-only", cartridge(local / "dumped"), extracted], check=True)
    if sha256((extracted / "code.bin").read_bytes()).hexdigest() != code_hash:
        raise SystemExit("Expected BE4E USA without updates. Stopping before recompilation.")
    subprocess.run([tools / "recomp.exe", "emit", extracted, dest / "generated"], check=True)


def hashes(directory: Path) -> dict:
    return {p.name: sha256(p.read_bytes()).digest() for p in directory.iterdir()
            if p.suffix in {".c", ".h"}}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", action="store_true", help="Compare with existing C and headers without writing over them")
    args = parser.parse_args()
    dest = local / "game"
    if args.verify:
        with tempfile.TemporaryDirectory(dir=root / "build") as temp:
            generate(Path(temp))
            baseline = hashes(dest / "generated")
            if not baseline or hashes(Path(temp) / "generated") != baseline:
                raise SystemExit("Generated files differ from the local baseline")
            print(f"Verified {len(baseline)} generated files against the local baseline.")
    else:
        generate(dest)
