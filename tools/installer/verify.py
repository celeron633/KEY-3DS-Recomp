"""Verify the final single-file executable from the packaging environment."""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from PyInstaller.archive.readers import CArchiveReader

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from target import BIN, CTR, GAME, RECOMP
from package import runtime_files


def verify(exe):
    files = {Path(name) for name in CArchiveReader(str(exe)).toc}
    required = {p.relative_to(ROOT) for p in (CTR, RECOMP, *runtime_files().values())}
    required.update({Path("assets/Kirbys_Epic_Yarn_Concept-Art.png"), Path("scripts/packages.json")})
    if required - files:
        raise SystemExit(f"Missing setup files: {required - files}")
    for file in files:
        if (file.suffix.lower() in {".cci", ".3ds", ".cxi", ".cia", ".pdb", ".cpp"}
                or file.name.lower() in {"be4e.dll", "be4e.so", "rom.path", "code.bin", "settings.json"}
                or file.is_relative_to(GAME.relative_to(ROOT)) or file.is_relative_to(BIN.relative_to(ROOT) / "data")
                or file.is_relative_to(BIN.relative_to(ROOT) / "captures") or file.is_relative_to("local")):
            raise SystemExit(f"Unexpected setup file: {file}")
    with TemporaryDirectory(dir=exe.parents[1]) as work:
        report = Path(work) / "self-test.log"
        env = dict(os.environ, KEY3DS_SELF_TEST_LOG=str(report))
        if sys.platform == "linux":
            env["QT_QPA_PLATFORM"] = "offscreen"
        try:
            subprocess.run([exe, "--self-test"], cwd=work, env=env, check=True, timeout=60)
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
            details = report.read_text(encoding="utf-8") if report.exists() else "No self-test log was created."
            print(details, file=sys.stderr, flush=True)
            raise
    print(f"Verified {exe.name} ({exe.stat().st_size / 1048576:.1f} MiB)")


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve())
