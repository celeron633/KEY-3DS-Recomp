"""Linux desktop entries and launching outside the PyInstaller environment."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from target import native

MARKER = "X-KEY3DS-Setup=true"
READY = ("Uses system Clang, CMake 3.24+ and Ninja. Updates keep your saves.",
         "使用系统的 Clang、CMake 3.24+ 和 Ninja。更新时保留存档和设置。")
PLUGINS = ("libqxcb.so", "libqwayland.so", "libqoffscreen.so", "libqico.so")


def tool_cache():
    base = Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache")
    if not base.is_absolute():
        base = Path.home() / ".cache"
    return base / "KEY-3DS-Setup/build/tools"


def open_result(out, play):
    subprocess.Popen([out / native.APP] if play else ["xdg-open", out], cwd=out, start_new_session=True,
                     env=native.environment(None))


def exec_field(exe):
    # Desktop entries unescape the string before splitting the Exec arguments.
    value = str(exe)
    if any(c in value for c in "\r\n"):
        raise OSError("Desktop entry paths cannot contain line breaks")
    for c in ('\\', '"', '$', chr(96)):
        value = value.replace(c, '\\' + c)
    return 'Exec="' + value.replace('\\', '\\\\').replace('%', '%%') + '"'


def shortcut(exe, desktop):
    link = desktop / "KEY-3DS.desktop"
    if link.is_symlink() or (link.exists() and MARKER.encode() not in link.read_bytes().splitlines()):
        raise FileExistsError(f"Unrelated desktop item: {link}")
    with TemporaryDirectory(dir=desktop) as temp:
        staged = Path(temp) / link.name
        staged.write_text(f"[Desktop Entry]\nType=Application\nName=KEY-3DS\n{exec_field(exe)}\n"
                          f"Terminal=false\nCategories=Game;\n{MARKER}\n", encoding="utf-8")
        staged.chmod(0o755)
        staged.replace(link)
    return link


def verify_shortcut(link, exe):
    if not os.access(link, os.X_OK) or exec_field(exe) not in link.read_text(encoding="utf-8").splitlines():
        raise AssertionError(f"Invalid desktop entry: {link}")
