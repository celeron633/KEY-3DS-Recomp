"""Single-file Qt Widgets setup. Never collect build/bin or build/game recursively."""
from pathlib import Path
import sys

root = Path(SPECPATH).parents[1]
sys.path.insert(0, str(root / "scripts"))
from package import runtime_files

assets = [
    "assets/Kirbys_Epic_Yarn_Concept-Art.png", "scripts/packages.json", "CMakeLists.txt",
    "module/CMakeLists.txt", "module/module.c", "include/recomp.h", "include/recomp_module.h",
    "src/cpu/arm_ops.c", "src/app/KEY-3DS.ico", "build/tools/release/ctrx.exe", "build/tools/release/recomp.exe",
]
assets.extend(file.relative_to(root) for file in runtime_files().values())
analysis = Analysis(
    [str(root / "tools/installer/app.py")],
    pathex=[str(root / "scripts")],
    datas=[(str(root / asset), str(Path(asset).parent)) for asset in assets],
)


def needed(entry):
    name = Path(entry[0]).as_posix()
    # The host executable already has its SDL DLL in build/bin.
    if name in ("SDL3.dll", "PySide6/opengl32sw.dll"):
        return False
    # Fusion widgets, PNG artwork and native dialogs require no GL or multimedia plugins.
    if name.startswith("PySide6/plugins/"):
        return name.endswith(("/qwindows.dll", "/qico.dll"))
    if name.startswith("PySide6/translations/"):
        return name.endswith("/qtbase_zh_CN.qm")
    return True


pyz = PYZ(analysis.pure)
exe = EXE(
    pyz, analysis.scripts,
    [item for item in analysis.binaries if needed(item)],
    [item for item in analysis.datas if needed(item)],
    [], name="KEY-3DS-Setup", console=False, upx=False, icon=str(root / "src/app/KEY-3DS.ico"),
)
