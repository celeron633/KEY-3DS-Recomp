"""Build a private, portable Windows ZIP from an explicit list of release files."""
import os
import tempfile
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "build/bin"
PORTABLE = ROOT / "scripts/windows/portable"
OUTPUT = ROOT / "build/package/KEY-3DS-win64.zip"


def payload(rom: Path):
    files = {name: BIN / name for name in (
        "KEY-3DS.exe", "modules/be4e.dll", "SDL3.dll",
        "LICENSE", "SDL3-LICENSE.txt", "IMGUI-LICENSE.txt", "JSON-LICENSE.txt", "THIRD-PARTY.txt",
    )}
    redist = os.environ.get("VCToolsRedistDir")
    if not redist:
        raise SystemExit("Install the MSVC x64 redistributable files or set VCToolsRedistDir.")
    crt = list((Path(redist) / "x64").glob("Microsoft.VC*.CRT"))
    if len(crt) != 1:
        raise SystemExit(f"Expected one x64 MSVC CRT directory in {redist}")
    for name in ("msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll"):
        files[name] = crt[0] / name
    files["README.txt"] = PORTABLE / "README.txt"
    files["game" + rom.suffix.lower()] = rom
    for path in files.values():
        if not path.is_file() or not path.stat().st_size:
            raise SystemExit(f"Missing or empty package input: {path}")
    return files


def package(rom: Path):
    files = payload(rom)
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    # Keep the previous playable ZIP intact if writing or validation fails.
    with tempfile.TemporaryDirectory(dir=OUTPUT.parent) as temp:
        archive = Path(temp) / OUTPUT.name
        print(f"Packing {len(files)} files including your private cartridge dump...", flush=True)
        with ZipFile(archive, "w", ZIP_DEFLATED, compresslevel=1) as out:
            for name, path in files.items():
                out.write(path, f"KEY-3DS/{name}")
        with ZipFile(archive) as check:
            for name, path in files.items():
                if check.getinfo(f"KEY-3DS/{name}").file_size != path.stat().st_size:
                    raise SystemExit(f"Size mismatch: {name}")
            bad = check.testzip()
            if bad:
                raise SystemExit(f"ZIP validation failed: {bad}")
        archive.replace(OUTPUT)
    print(f"Ready: {OUTPUT} ({OUTPUT.stat().st_size:,} bytes)")
    print("Extract the whole ZIP, then run KEY-3DS/KEY-3DS.exe. For personal use only.")


if __name__ == "__main__":
    import argparse
    from cartridge import cartridge
    from windows import msvc

    parser = argparse.ArgumentParser(description="Package existing binaries. Use build.py package for a full build.")
    parser.add_argument("--rom", required=True, type=cartridge)
    args = parser.parse_args()
    msvc.configure()
    package(args.rom)
