# KEY-3DS-Recomp

**English** · [简体中文](README.zh-CN.md)

A PC port of the US edition of *Kirby's Extra Epic Yarn* for Nintendo 3DS, built using static recompilation. The build tools turn your cartridge dump into a native game module. The C++ runtime handles dual-screen rendering, input, audio, and saves.

**Current status** — On Windows x64 with Vulkan at 2× internal resolution, a replay from a fresh start reached Patch Castle in Normal Mode and confirmed character movement. The same stage and movement have been verified on [WSL Debian 13 x86_64](docs/build/README.md#linux-x86_64) using software Vulkan. A full playthrough, loading saves after restarting, and audio playback through speakers remain unverified.

## Screenshots

| Title screen | Castle entrance | Patch Castle |
| :---: | :---: | :---: |
| [![Title logo above the Begin button](assets/screenshots/title.png)](assets/screenshots/title.png) | [![Prince Fluff and Kirby at the castle door](assets/screenshots/castle-entrance.png)](assets/screenshots/castle-entrance.png) | [![Jump tutorial above the Treasures panel](assets/screenshots/patch-castle.png)](assets/screenshots/patch-castle.png) |

## Quick start

With [RecompLauncher](https://recomplauncher.com/), select your decrypted US BE4E cartridge (.cci or .3ds) in Easy Setup. Keep the file in place for Play. The launcher and the in-game Esc menu share `recompdata/settings.json`. Manual setup uses a separate `data/` folder.

On Linux x86_64, extract the `linux-x86_64.tar.gz` archive from the release, run `./KEY-3DS-Setup` and select your cartridge dump. Setup uses system Clang, CMake 3.24+ and Ninja. It lists missing tools before installation. To build the [Linux installer](docs/build/README.md#linux-图形安装器) from source, run `python3 scripts/build.py installer`.

For a Windows installer, run `python scripts/build.py installer` from the project root with Python 3.12 or newer. The [Launcher workflow](.github/workflows/launcher.yml) builds and verifies both installers without a cartridge. Open `build/package/KEY-3DS-Setup.exe` and select your decrypted US cartridge dump. The default library is `%USERPROFILE%\Games`, with the game in its own `KEY-3DS` subfolder. The first installation downloads the compiler. Updates preserve the entire `data/` folder.

If you've already built the game on this PC, double-click `build/bin/KEY-3DS.exe`. For your first build, follow these steps.

### 1. Prepare your cartridge dump

Use your own decrypted US cartridge dump (`CTR-P-BE4E`) without updates. Check the [version and file hashes](docs/architecture/be4e.md). You can keep your `.cci` or `.3ds` file under its current name and location.

### 2. Install the build tools

On Windows x64, install Python 3.12 or newer. The first build downloads LLVM-MinGW, CMake, Ninja, Rust (GNU), Cargo and the required libraries into `build/tools/`. Visual Studio and the Windows SDK are unnecessary. To prefetch everything without a cartridge, run `python scripts/bootstrap.py` from the project root.

### 3. Build and launch

Run these commands from the project root. Replace the example path with your dump's path. Relative paths are resolved from the directory where you run the command.

```text
python scripts/build.py --rom "D:/Games/BE4E.3ds"
build\bin\KEY-3DS.exe
```

The script extracts the program, generates C code, and builds the game module and runtime. Keep the dump in place. The runtime reads game assets from it each time you play. This repository contains no cartridge dump, generated game code, or game DLL.

### 4. Build a portable ZIP

```text
python scripts/build.py package --rom "D:/Games/BE4E.3ds"
```

Extract the entire `build/package/KEY-3DS-win64.zip` archive and double-click `KEY-3DS.exe`. The ZIP includes your personal cartridge dump and game module. Keep it private. Existing saves and settings stay on the build machine.

## Default controls

| 3DS control | Keyboard / mouse |
| --- | --- |
| D-pad / Circle Pad | Arrow keys / WASD |
| A / B / X / Y | K / J / I / U |
| L / R · ZL / ZR | Q / E · 1 / 3 |
| Start / Select | Enter / Backspace |
| Touch screen | Left-click the bottom screen |
| Toggle fullscreen | F11 |
| In-game settings | Esc |

Press Esc to open the menu. Use Q / E to switch tabs, arrows to select and adjust, and Enter to confirm. S saves, D discards pending changes, and Esc saves and closes. Gameplay continues in the background.

Launching the EXE directly creates `build/bin/data/settings.json` on first use. Internal resolution defaults to 2×. The runtime uses the dump selected at build time unless `game.rom` specifies an absolute path or a path relative to the EXE. Clear this setting if an older configuration still points to a previous dump.

Saves are stored in `build/bin/data/state/games/00040000001d1e00/save/`. Automated replays use separate save directories. Press F12 to save a screenshot and recent audio events in `captures/` next to the EXE.

## Testing and development

From the project root, run `python tests/replay/run.py check` for a 600-frame title screen check or `python tests/replay/run.py stage` for an 8,300-frame replay through the start of the first stage. Logs and screenshots are saved under `build/run/replay-*/`.

When a function entry is missing from the native module, the host falls back to the ARM11 interpreter. During normal play, the first miss creates `build/bin/data/arm-misses.tsv` with the address, instruction set, and link register.

Further documentation is in Simplified Chinese.

[Build guide](docs/build/README.md) · [Runtime architecture](docs/architecture/README.md) · [C++ file index](docs/development/README.md) · [Test results](docs/testing/README.md) · [Documentation index](docs/README.md)

## License and credits

This project is derived from [Clockwork](https://github.com/watchmakerers/clockwork/tree/118cdcaee63d2f79b1ee36e2908eb8911e776f04) and is licensed under [GPL-3.0-only](LICENSE). See the [third-party notices](licenses/third-party.txt) for upstream copyright and license terms.
