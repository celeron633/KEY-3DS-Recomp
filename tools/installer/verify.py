"""Verify the final single-file executable from the packaging environment."""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from PyInstaller.archive.readers import CArchiveReader


def verify(exe):
    files = {Path(name) for name in CArchiveReader(str(exe)).toc}
    required = {
        Path("build/bin/KEY-3DS.exe"), Path("build/bin/SDL3.dll"),
        Path("build/tools/release/ctrx.exe"), Path("build/tools/release/recomp.exe"),
        Path("assets/Kirbys_Epic_Yarn_Concept-Art.png"), Path("scripts/packages.json"),
    }
    if required - files:
        raise SystemExit(f"Missing setup files: {required - files}")
    for file in files:
        if (file.suffix.lower() in {".cci", ".3ds", ".cxi", ".cia", ".pdb", ".cpp"}
                or file.name.lower() in {"be4e.dll", "rom.path", "code.bin", "settings.json"}
                or file.is_relative_to("build/game") or file.is_relative_to("build/bin/data")
                or file.is_relative_to("build/bin/captures") or file.is_relative_to("local")):
            raise SystemExit(f"Unexpected setup file: {file}")
    with TemporaryDirectory(dir=exe.parents[1]) as work:
        report = Path(work) / "self-test.log"
        env = dict(os.environ, KEY3DS_SELF_TEST_LOG=str(report))
        try:
            subprocess.run([exe, "--self-test"], cwd=work, env=env, check=True, timeout=60)
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
            details = report.read_text(encoding="utf-8") if report.exists() else "No self-test log was created."
            print(details, file=sys.stderr, flush=True)
            raise
    print(f"Verified {exe.name} ({exe.stat().st_size / 1048576:.1f} MiB)")


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve())
