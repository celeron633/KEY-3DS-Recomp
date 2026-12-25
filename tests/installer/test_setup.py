"""Run with python tests/installer/test_setup.py. No cartridge or PySide required."""
from pathlib import Path
from struct import pack_into
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "scripts"), str(ROOT / "tools/installer")]
from target import native
from pipeline import TITLE_ID, Text, destination, check_output, inspect_rom, publish, setup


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
        with patch("pipeline.GAMES", self.root):
            self.assertEqual(destination(self.root), self.root / "KEY-3DS")
            self.assertEqual(destination(self.out), self.out)
            (self.root / native.APP).touch()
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

    @unittest.skipUnless(sys.platform == "linux", "Linux system tools")
    def test_missing_tools_before_copy(self):
        with patch.dict("os.environ", PATH=""), patch("pipeline.install") as download:
            issue = native.tool_issue("module")
            self.assertIn("sudo apt install build-essential clang cmake ninja-build", issue[1])
            with self.assertRaisesRegex(ValueError, "clang"):
                setup(self.rom, self.out, None, None)
            download.assert_not_called()
            self.assertEqual(list(self.out.iterdir()), [self.out / "data"])

    @unittest.skipUnless(sys.platform == "linux", "Linux system tools")
    def test_cmake_version_and_retry(self):
        with patch("shutil.which", return_value="/bin/tool"), patch("subprocess.check_output") as version:
            version.return_value = "cmake version 3.23.0"
            self.assertIn("cmake >= 3.24", native.tool_issue("module")[0])
            version.return_value = "cmake version 3.24.0"
            self.assertIsNone(native.tool_issue("module"))
            self.assertEqual(native.NATIVE, ())

    @unittest.skipUnless(sys.platform == "linux", "Linux desktop entries")
    def test_desktop_shortcut(self):
        from desktop import shell

        exe = self.out / 'Game 100% "$test"' / native.APP
        link = shell.shortcut(exe, self.root)
        shell.verify_shortcut(link, exe)
        self.assertIn("100%%", link.read_text())
        self.assertEqual(shell.shortcut(exe, self.root), link)
        link.write_text("unrelated")
        with self.assertRaises(FileExistsError):
            shell.shortcut(exe, self.root)
        self.assertEqual(link.read_text(), "unrelated")

    def test_upgrade_and_rollback(self):
        name = native.APP
        target = self.out / name
        target.write_bytes(b"old")
        check_output(self.out, self.rom)
        for fail in (True, False):
            stage = self.root / str(fail)
            stage.mkdir()
            files = {name: stage / name}
            files[name].write_bytes(b"new")
            if fail:
                files["missing.txt"] = stage / "missing"
                with self.assertRaises(FileNotFoundError):
                    publish(files, self.out, stage)
                self.assertEqual(target.read_bytes(), b"old")
            else:
                publish(files, self.out, stage)
                self.assertEqual(target.read_bytes(), b"new")
            self.assertEqual(self.save.read_bytes(), b"original save")


if __name__ == "__main__":
    unittest.main()
