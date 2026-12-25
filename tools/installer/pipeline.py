"""Check a cartridge and build only the user's game module in a private workspace."""
from hashlib import sha256
from pathlib import Path
import re
import shutil
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import NamedTuple

from bootstrap import install
from desktop import shell
from target import BIN, CTR, RECOMP, ROOT, TARGET, TOOLS, native
from build import configure_command
from generate import CODE_HASH
from package import runtime_files

TITLE_ID = 0x00040000001D1E00


class Text(NamedTuple):
    en: str
    zh: str

    def __str__(self):
        return self.en


GAMES = Path.home() / "Games"


def destination(folder: Path) -> Path:
    # The default is a shared game library. Keep the other games separate.
    if folder == GAMES.resolve() and not (folder / native.APP).is_file():
        game = folder / "KEY-3DS"
        if game.is_symlink() or game.is_junction():
            raise ValueError(Text("The KEY-3DS folder must not be a link.", "KEY-3DS 目录不能是链接。"))
        return game
    return folder


def inspect_rom(path: Path):
    if path.suffix.lower() not in (".cci", ".3ds") or not path.is_file():
        raise ValueError(Text("Choose a decrypted .cci or .3ds cartridge image.", "请选择已解密的 .cci 或 .3ds 卡带文件。"))
    with path.open("rb") as stream:
        header = stream.read(512)
        if len(header) != 512 or header[256:260] != b"NCSD":
            raise ValueError(Text("Missing NCSD header. Check the cartridge format.", "找不到 NCSD 卡带头，请检查文件格式。"))
        start, size = (x * 512 for x in unpack_from("<II", header, 0x120))
        if start < 512 or size < 0x600 or start + size > path.stat().st_size:
            raise ValueError(Text("The main partition is incomplete. Export the cartridge again.", "卡带主分区不完整，请重新导出镜像。"))
        stream.seek(start)
        data = stream.read(0x600)
        if data[0x100:0x104] != b"NCCH" or not data[0x18D] & 2:
            raise ValueError(Text("No executable NCCH partition was found.", "未找到可执行的 NCCH 主分区。"))
        # Some older dumpers leave NoCrypto unset. Verify actual plaintext too.
        plain = (unpack_from("<I", data, 0x180)[0] >= 0x400
                 and unpack_from("<I", data, 0x210)[0] == 0x100000
                 and data[0x400:0x408] == data[0x118:0x120])
        if not data[0x18F] & 4 and not plain:
            raise ValueError(Text("This cartridge is encrypted. Choose your decrypted dump.", "卡带仍处于加密状态，请使用自己导出的已解密镜像。"))
        unit = 512 << data[0x18E]

        def region(at):
            offset, length = (x * unit for x in unpack_from("<II", data, at))
            if offset < 0x600 or length < 512 or offset + length > size:
                raise ValueError(Text("ExeFS or RomFS extends beyond the partition. Check the dump.", "ExeFS 或 RomFS 分区越界，请检查镜像完整性。"))
            stream.seek(start + offset)
            return stream.read(512)

        exefs = region(0x1A0)
        entries = [exefs[i:i+8].rstrip(b"\0") for i in range(0, 160, 16) if exefs[i]]
        if (b".code" not in entries or region(0x1B0)[:4] != b"IVFC"
                or any(not re.fullmatch(rb"[.a-zA-Z0-9_-]+", name) or name in (b".", b"..") for name in entries)):
            raise ValueError(Text("ExeFS or RomFS is encrypted or damaged. Check the original cartridge.", "ExeFS 或 RomFS 未解密或已损坏，请检查原始卡带。"))
        title = unpack_from("<Q", data, 0x118)[0]
        if title != TITLE_ID:
            raise ValueError(Text(f"Wrong Title ID {title:016X}. Expected US BE4E ({TITLE_ID:016X}).", f"Title ID 不匹配。实际为 {title:016X}，需要美版 BE4E（{TITLE_ID:016X}）。"))
        if not plain:
            raise ValueError(Text("The extended header is encrypted or damaged. Export the cartridge again.", "扩展头未解密或已损坏，请重新导出镜像。"))


def check_output(out, rom):
    if out == Path(out.anchor) or (out.exists() and not out.is_dir()):
        raise ValueError(Text("Select a game folder, not a drive root or a file.", "请选择单独的游戏文件夹，不能使用磁盘根目录或文件。"))
    if out == ROOT or any(out.is_relative_to(path) for path in (BIN, TOOLS, TARGET)):
        raise ValueError(Text("Choose a separate folder outside the project build files.", "请选择独立的输出目录，避免覆盖构建文件。"))
    if out.exists() and not (out / native.APP).is_file():
        conflicts = [p for p in out.iterdir() if p.name.lower() != "data" and p != rom]
        if conflicts:
            raise ValueError(Text("This folder contains other files. Choose an empty folder or an existing KEY-3DS installation.", "目录中已有其他文件，请选择空目录或已有的 KEY-3DS 安装目录。"))
    check_modules(out)


def check_modules(out):
    modules = out / "modules"
    if modules.is_symlink() or modules.is_junction() or (modules.exists() and not modules.is_dir()):
        raise ValueError(Text("The modules folder must be a regular directory, not a link or file.", "modules 必须是普通目录，不能是文件或链接。"))


def publish(files, out, stage):
    # Replace only allowlisted files. Keep backups on the same volume until commit.
    changed = []
    try:
        for name, source in files.items():
            target = out / name
            if target.is_symlink() or target.is_junction() or (target.exists() and not target.is_file()):
                raise ValueError(Text(f"The destination is not a regular file: {target}", f"目标不是普通文件：{target}"))
            target.parent.mkdir(exist_ok=True)
            backup = stage / "old" / name
            if target.exists():
                backup.parent.mkdir(parents=True, exist_ok=True)
                target.replace(backup)
            changed.append((target, backup))
            source.replace(target)
    except Exception:
        for target, backup in reversed(changed):
            if backup.exists():
                backup.replace(target)
            else:
                target.unlink(missing_ok=True)
        raise


def run(command, work, log, progress, env=None):
    if env is None:
        env = native.environment(None)
    log(subprocess.list2cmdline(command))
    with subprocess.Popen(command, cwd=work, env=env, stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                          encoding="utf-8", errors="replace", creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)) as proc:
        for line in proc.stdout:
            log(line.rstrip())
            match = re.match(r"\[(\d+)/(\d+)\]", line)
            if match:
                done, total = map(int, match.groups())
                progress(32 + 62 * done // total, Text(f"Compiling game module   {done} / {total}", f"编译游戏模块   {done} / {total}"))
    if proc.returncode:
        raise RuntimeError(Text(f"{Path(command[0]).name} failed with exit code {proc.returncode}. See the log for details.", f"{Path(command[0]).name} 失败，退出码 {proc.returncode}。请查看下方日志。"))


class CartridgeError(ValueError):
    pass


def build_module(rom, work, tools, progress, log):
    extracted = work / "extracted"
    generated = work / "generated"
    run([CTR, "--code-only", rom, extracted], work, log, progress)
    digest = sha256((extracted / "code.bin").read_bytes()).hexdigest()
    log(f"code.bin SHA-256: {digest}")
    if digest != CODE_HASH:
        raise CartridgeError(Text("Unsupported game version. Use the original US cartridge without updates.", "游戏程序版本不匹配，请使用未叠加更新的美版卡带。"))
    for index, name in enumerate(native.NATIVE):
        value = 10 + index * 5
        progress(value, Text(f"Preparing {name}", f"准备编译工具   {name}"))
        install(name, tools, log, lambda tool, size: progress(
            value, Text(f"Downloading and verifying {tool}   ·   {size / 1048576:.1f} MiB", f"下载并校验 {tool}   ·   {size / 1048576:.1f} MiB")))
    progress(25, Text("Generating game code", "生成游戏代码"))
    run([RECOMP, "emit", extracted, generated], work, log, progress)
    progress(32, Text(f"Configuring {native.COMPILER}", f"配置 {native.COMPILER}"))
    env = native.environment(tools)
    build = work / "module"
    command = configure_command("module", build, tools, generated)
    run([*command, f"-DKEY3DS_BIN_DIR={work / 'bin'}"], work, log, progress, env)
    run([command[0], "--build", build, "--target", "be4e", "-j", "6"], work, log, progress, env)
    return work / "bin" / native.MODULE


def setup(rom, out, progress, log):
    issue = native.tool_issue("module")
    if issue:
        details = " ".join(issue)
        raise ValueError(Text(f"Install the build tools and retry. {details}", f"请安装编译工具后重试。{details}"))
    progress(1, Text("Checking cartridge format and encryption", "检查卡带格式与解密状态"))
    inspect_rom(rom)
    log(f"US BE4E · Title ID {TITLE_ID:016X}")
    check_output(out, rom)
    tools = shell.tool_cache().resolve() if getattr(sys, "frozen", False) else TOOLS
    if out.is_relative_to(tools) or tools.is_relative_to(out):
        raise ValueError(Text("The installation folder overlaps the tool cache. Choose another folder.", "输出目录与安装工具缓存重叠，请选择其他目录。"))
    tools.mkdir(parents=True, exist_ok=True)
    out.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=tools.parent) as temp, TemporaryDirectory(dir=out, prefix=".setup-") as staging:
        work, stage = Path(temp), Path(staging)
        # Keep the existing filename on upgrades so settings remain valid.
        existing = [name for name in ("game.cci", "game.3ds") if (out / name).exists()]
        if len(existing) > 1:
            raise ValueError(Text("Both game.cci and game.3ds exist. Keep only the image you want to use.", "目录中同时存在 game.cci 和 game.3ds，请先确认要保留的镜像。"))
        game = existing[0] if existing else "game" + rom.suffix.lower()
        progress(4, Text("Copying and verifying cartridge", "复制并校验卡带"))
        copy = stage / game
        shutil.copyfile(rom, copy)
        inspect_rom(copy)
        module = build_module(copy, work, tools, progress, log)
        progress(96, Text("Installing game files", "整理运行文件"))
        files = runtime_files()
        files[native.MODULE] = module
        for name, source in files.items():
            target = stage / name
            target.parent.mkdir(exist_ok=True)
            shutil.copyfile(source, target)
            if name == native.APP:
                target.chmod(0o755)
        check_modules(out)
        names = list(files)
        if out / game != rom:
            names.append(game)
        publish({name: stage / name for name in names}, out, stage)
    progress(100, Text("Installation complete. Your game is ready.", "安装完成，可以开始游戏了"))
