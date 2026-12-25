"""Windows Shell integration."""
import os
from pathlib import Path
from tempfile import TemporaryDirectory

from target import native

READY = ("The first install downloads the compiler. Updates keep your saves.",
         "首次安装需联网下载编译工具。更新时会保留存档和设置。")
PLUGINS = ("qwindows.dll", "qico.dll")


def tool_cache():
    return Path(os.environ["LOCALAPPDATA"]) / "KEY-3DS-Setup/build/tools"


def open_result(out, play):
    os.startfile(out / native.APP if play else out, cwd=out)


def shortcut(exe, desktop):
    from PySide6.QtCore import QFile

    link = desktop / "KEY-3DS.lnk"
    if link.exists() and Path(QFile(link.as_posix()).symLinkTarget()).name.lower() != native.APP.lower():
        raise FileExistsError(f"Unrelated desktop item: {link}")
    with TemporaryDirectory(dir=desktop) as temp:
        staged = Path(temp) / link.name
        source = QFile(exe.as_posix())
        if not source.link(staged.as_posix()):
            raise OSError(f"{link}: {source.errorString()}")
        staged.replace(link)
    return link


def verify_shortcut(link, exe):
    from PySide6.QtCore import QFile

    target = QFile(link.as_posix()).symLinkTarget()
    if not target or not exe.samefile(target):
        raise AssertionError(f"Shortcut points to {target!r}, expected {exe}")
