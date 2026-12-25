"""Single-file Qt Widgets setup. Never collect build/bin or build/game recursively."""
from pathlib import Path
import sys

root = Path(SPECPATH).parents[1]
sys.path.insert(0, str(root / "scripts"))
sys.path.insert(0, str(root / "tools/installer"))
from desktop import shell
from target import CTR, RECOMP
from package import runtime_files

assets = [
    "assets/Kirbys_Epic_Yarn_Concept-Art.png", "scripts/packages.json", "CMakeLists.txt",
    "module/CMakeLists.txt", "module/module.c", "include/recomp.h", "include/recomp_module.h",
    "src/cpu/arm_ops.c", "src/app/KEY-3DS.ico",
]
assets.extend(file.relative_to(root) for file in runtime_files().values())
analysis = Analysis(
    [str(root / "tools/installer/app.py")],
    pathex=[str(root / "scripts")],
    binaries=[(str(path), str(path.parent.relative_to(root))) for path in (CTR, RECOMP)],
    datas=[(str(root / asset), str(Path(asset).parent)) for asset in assets],
)


def needed(entry):
    name = Path(entry[0]).as_posix()
    # The host executable already has its SDL DLL in build/bin.
    if name in ("SDL3.dll", "PySide6/opengl32sw.dll"):
        return False
    # Fusion widgets, PNG artwork and native dialogs require no GL or multimedia plugins.
    if name.startswith(("PySide6/plugins/", "PySide6/Qt/plugins/")):
        return Path(name).name in shell.PLUGINS or "/wayland-" in name
    if name.startswith(("PySide6/translations/", "PySide6/Qt/translations/")):
        return name.endswith("/qtbase_zh_CN.qm")
    return True


pyz = PYZ(analysis.pure)
exe = EXE(
    pyz, analysis.scripts,
    [item for item in analysis.binaries if needed(item)],
    [item for item in analysis.datas if needed(item)],
    [], name="KEY-3DS-Setup", console=False, upx=False, icon=str(root / "src/app/KEY-3DS.ico") if sys.platform == "win32" else None,
)
