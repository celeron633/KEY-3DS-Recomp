"""Run with python tests/installer/test_setup.py. No cartridge or PySide required."""
from pathlib import Path
from struct import pack_into
import sys
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "scripts"), str(ROOT / "tools/installer")]
from pipeline import TITLE_ID, Text, destination, check_output, inspect_rom, publish


def image(title=TITLE_ID, encrypted=False):
    data = bytearray(0xC00)
    data[0x100:0x104] = b"NCSD"
    pack_into("<II", data, 0x120, 1, 5)
    ncch = memoryview(data)[512:]
    ncch[0x100:0x104] = b"NCCH"
    ncch[0x18D] = 2
    pack_into("<Q", ncch, 0x118, title)
    pack_into("<I", ncch, 0x180, 0x400)
    if not encrypted:
        pack_into("<I", ncch, 0x210, 0x100000)
        pack_into("<Q", ncch, 0x400, title)
    pack_into("<II", ncch, 0x1A0, 3, 1)
    pack_into("<II", ncch, 0x1B0, 4, 1)
    ncch[0x600:0x605] = b".code"
    ncch[0x800:0x804] = b"IVFC"
    return data


class InstallerTests(unittest.TestCase):
    def setUp(self):
        folder = ROOT / "build/run"
        folder.mkdir(parents=True, exist_ok=True)
        temp = TemporaryDirectory(dir=folder)
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.rom = self.root / "卡带 01.3DS"
        self.out = self.root / "game"
        self.save = self.out / "data/state/save.dat"
        self.save.parent.mkdir(parents=True)
        self.save.write_bytes(b"original save")

    def test_plain_and_legacy(self):
        data = image()
        for flag in (0, 4):
            data[0x38F] = flag
            self.rom.write_bytes(data)
            inspect_rom(self.rom)

    def test_invalid_images(self):
        for data, message in [(b"bad", "NCSD"), (image()[:-1], "incomplete"),
                              (image(123, True), "encrypted"), (image(123), "000000000000007B")]:
            with self.subTest(message=message):
                self.rom.write_bytes(data)
                with self.assertRaisesRegex(ValueError, message):
                    inspect_rom(self.rom)

    def test_bilingual_error(self):
        self.rom.write_bytes(image(123, True))
        with self.assertRaises(ValueError) as caught:
            inspect_rom(self.rom)
        reason = caught.exception.args[0]
        self.assertIsInstance(reason, Text)
        self.assertIn("encrypted", str(reason))
        self.assertIn("加密", reason.zh)

    def test_games_library(self):
        from unittest.mock import patch
        with patch("pipeline.GAMES", self.root):
            self.assertEqual(destination(self.root), self.root / "KEY-3DS")
            self.assertEqual(destination(self.out), self.out)
            (self.root / "KEY-3DS.exe").touch()
            self.assertEqual(destination(self.root), self.root)

    def test_partial_decryption(self):
        data = image()
        data[0x38F] = 4
        data[0xA00] = 0
        self.rom.write_bytes(data)
        with self.assertRaisesRegex(ValueError, "RomFS"):
            inspect_rom(self.rom)

    def test_output(self):
        check_output(self.out, self.rom)
        (self.out / "README.txt").write_text("unrelated")
        with self.assertRaises(ValueError):
            check_output(self.out, self.rom)

    def test_upgrade_and_rollback(self):
        name = "KEY-3DS.exe"
        target = self.out / name
        target.write_bytes(b"old")
        check_output(self.out, self.rom)
        for fail in (True, False):
            stage = self.root / str(fail)
            stage.mkdir()
            files = {name: stage / name}
            files[name].write_bytes(b"new")
            if fail:
                files["SDL3.dll"] = stage / "missing"
                with self.assertRaises(FileNotFoundError):
                    publish(files, self.out, stage)
                self.assertEqual(target.read_bytes(), b"old")
            else:
                publish(files, self.out, stage)
                self.assertEqual(target.read_bytes(), b"new")
            self.assertEqual(self.save.read_bytes(), b"original save")


if __name__ == "__main__":
    unittest.main()
