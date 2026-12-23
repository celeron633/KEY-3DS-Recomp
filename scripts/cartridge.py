"""Locate the base BE4E cartridge used by generation and packaging."""
from pathlib import Path


def cartridge(directory: Path) -> Path:
    for suffix in (".cci", ".3ds"):
        path = directory / ("Kirby's Extra Epic Yarn" + suffix)
        if path.is_file():
            return path
    raise SystemExit(f"Missing Kirby's Extra Epic Yarn.cci or .3ds in {directory}")


if __name__ == "__main__":
    print(cartridge(Path(__file__).resolve().parents[1] / "local/dumped"))
