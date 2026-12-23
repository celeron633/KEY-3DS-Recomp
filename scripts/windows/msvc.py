"""Select the x64 MSVC and Windows SDK tools for this Python process."""
import os
from pathlib import Path
import subprocess
import sys


def configure():
    if sys.platform != "win32":
        raise SystemExit("The current build requires Windows x64.")
    if os.environ.get("VSCMD_ARG_TGT_ARCH") == "x64" and os.environ.get("VSCMD_VER"):
        return

    import winreg

    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if not vswhere.is_file():
        raise SystemExit("Install Visual Studio with the MSVC x64 build tools.")
    install = subprocess.check_output([
        vswhere, "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
        "-property", "installationPath", "-utf8",
    ], encoding="utf-8").strip()
    if not install:
        raise SystemExit("MSVC x64 build tools not found.")
    vc = Path(install) / "VC"
    auxiliary = vc / "Auxiliary/Build"
    tools = vc / "Tools/MSVC" / (auxiliary / "Microsoft.VCToolsVersion.default.txt").read_text().strip()
    redist = auxiliary / "Microsoft.VCRedistVersion.default.txt"
    if redist.is_file():
        os.environ["VCToolsRedistDir"] = str(vc / "Redist/MSVC" / redist.read_text().strip())

    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows Kits\Installed Roots") as key:
            kits = Path(winreg.QueryValueEx(key, "KitsRoot10")[0])
    except FileNotFoundError:
        raise SystemExit("Install the Windows 10 or 11 SDK with x64 libraries.")

    # An SDK may be only partially installed. Pick the newest complete version.
    versions = []
    for include in (kits / "Include").glob("10.*"):
        version = include.name
        if not all(part.isdigit() for part in version.split(".")):
            continue
        files = (include / "um/Windows.h", include / "ucrt/stdio.h", kits / "bin" / version / "x64/rc.exe",
                 kits / "Lib" / version / "um/x64/kernel32.lib", kits / "Lib" / version / "ucrt/x64/ucrt.lib")
        if all(path.is_file() for path in files):
            versions.append(version)
    if not versions:
        raise SystemExit("Install the Windows 10 or 11 SDK with x64 libraries.")
    sdk = max(versions, key=lambda v: tuple(map(int, v.split("."))))
    include, lib = kits / "Include" / sdk, kits / "Lib" / sdk
    paths = [tools / "bin/Hostx64/x64", kits / "bin" / sdk / "x64", os.environ["PATH"]]
    headers = [tools / "include", *(include / name for name in ("ucrt", "shared", "um", "winrt", "cppwinrt"))]
    os.environ["PATH"] = os.pathsep.join(map(str, paths))
    os.environ["INCLUDE"] = os.pathsep.join(map(str, headers))
    os.environ["LIB"] = os.pathsep.join(map(str, [tools / "lib/x64", lib / "ucrt/x64", lib / "um/x64"]))
