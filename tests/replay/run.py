"""Run a title or stage replay in an isolated save directory."""
import argparse
from datetime import datetime
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
STAGE_INPUT = (
    "a@800,start@960,a@1100,a@1400,a@1650,a@1860,start@2050,a@2250,a@2450,a@2650,start@2830,"
    "a@3050,x@3350,a@3500,a@3750,a@4050,x@4300,a@4600,a@4900,a@5200,a@5550,up@5850,a@6150,"
    "a@6400,up@6650,a@6950,a@7200,a@7500,right@7800,a@7800,"
    + ",".join(f"right@{frame}" for frame in range(7810, 8001, 10))
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["check", "stage"])
    parser.add_argument("--rom", type=Path, help="Override the cartridge selected at build time")
    parser.add_argument("--interpret-entry", action="store_true", help="Exercise the ARM interpreter at entry")
    args = parser.parse_args()
    command = [ROOT / ("build/bin/KEY-3DS.exe" if os.name == "nt" else "build/linux/bin/KEY-3DS")]
    if args.rom:
        rom = args.rom.expanduser().resolve()
        if not rom.is_file() or rom.suffix.lower() not in (".cci", ".3ds"):
            parser.error(f"Expected a .cci or .3ds file: {rom}")
        command.extend(["--play", rom])

    stage = args.mode == "stage"
    out = ROOT / "build/run" / datetime.now().strftime("replay-%Y%m%d-%H%M%S-%f")
    (out / "frames").mkdir(parents=True)
    env = os.environ.copy()
    for key in ("KEY3DS_ASYNC_GPU", "KEY3DS_HEADLESS", "KEY3DS_DUMP_FRAMES", "KEY3DS_PRESS"):
        env.pop(key, None)
    # Software Vulkan on WSL can reach the title before the Begin animation finishes.
    title_frame = 600 if os.name == "nt" else 1000
    env.update(KEY3DS_HOME=str(out / "data"), KEY3DS_STATE_DIR=str(out / "state"),
               KEY3DS_FPS="1", KEY3DS_HIDDEN="1", KEY3DS_DIAG="1", SDL_AUDIO_DRIVER="dummy",
               KEY3DS_SCALE="2", KEY3DS_WINDOW_SCREENSHOT="frames/scene_:100:100:83" if stage else f"frames/scene_:{title_frame}:1:1")
    if args.interpret_entry:
        env["KEY3DS_INTERPRET_ENTRY"] = "1"
    if stage:
        env["KEY3DS_PRESS"] = STAGE_INPUT

    print(f"KEY-3DS {args.mode} -> {out}", flush=True)
    boot = out / "boot.log"
    with (out / "out.log").open("wb") as stdout, boot.open("wb") as stderr:
        try:
            result = subprocess.run(command, cwd=out, env=env, stdout=stdout, stderr=stderr,
                                    timeout=300 if stage else 60, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        except subprocess.TimeoutExpired:
            raise SystemExit(f"Replay timed out. See {boot}")
    log = boot.read_text(encoding="utf-8", errors="replace")
    last = out / "frames" / ("scene_82.png" if stage else "scene_0.png")
    required = ("renderer active (vulkan)", "39940 functions", "APT GetSharedFont: CFNU")
    if result.returncode or "fatal:" in log or not all(item in log for item in required) or not last.is_file():
        print("\n".join(log.splitlines()[-15:]))
        raise SystemExit(f"Replay failed (exit {result.returncode}). See {boot}")
    samples = re.findall(r"^fps: ([0-9.]+)", log, re.MULTILINE)
    if not samples or not re.search(r"scene: top [1-9]\d* draws .*bottom [1-9]\d* draws", log):
        raise SystemExit(f"Missing dual-screen statistics. See {boot}")
    if not 0 < float(samples[-1]) <= 35:
        raise SystemExit(f"Unexpected top-screen FPS {samples[-1]}. See {boot}")
    print(f"Replay finished. Inspect {last} to confirm the scene.")


if __name__ == "__main__":
    main()
