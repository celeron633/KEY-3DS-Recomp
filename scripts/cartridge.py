"""Resolve a user-supplied cartridge relative to the invoking directory."""
import argparse
from pathlib import Path


def cartridge(value: str) -> Path:
    path = Path(value).expanduser().resolve()
    if path.suffix.lower() not in (".cci", ".3ds"):
        raise argparse.ArgumentTypeError("Expected a .cci or .3ds cartridge")
    if not path.is_file() or not path.stat().st_size:
        raise argparse.ArgumentTypeError(f"Missing or empty cartridge: {path}")
    return path
