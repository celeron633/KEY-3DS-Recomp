from hashlib import sha256
from pathlib import Path
from shutil import copyfile
from urllib.request import urlopen
from zipfile import ZipFile

root = Path(__file__).resolve().parents[1]
work = root / "build/deps"
work.mkdir(exist_ok=True, parents=True)
version = "3.4.16"
sdk = work / f"SDL3-{version}"
archive = work / "sdl.zip"
url = f"https://github.com/libsdl-org/SDL/releases/download/release-{version}/SDL3-devel-{version}-VC.zip"
digest = "1a784cb2a5c64d56fe7a62090fe9d242d9865f235e4ea9678f1a6ba4e693e7de"
if not archive.exists():
    with urlopen(url, timeout=45) as response:
        data = response.read()
    if sha256(data).hexdigest() != digest:
        raise RuntimeError("Unexpected SDL3 download")
    archive.write_bytes(data)
if sha256(archive.read_bytes()).hexdigest() != digest:
    raise RuntimeError(f"Check the SDL3 SDK archive: {archive}")
with ZipFile(archive) as z:
    for item in z.infolist():
        if not item.filename.startswith(sdk.name + "/") or item.is_dir():
            continue
        path = work / item.filename
        content = z.read(item)
        if not path.exists() or path.read_bytes() != content:
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(content)
dest = root / "build/bin"
dest.mkdir(exist_ok=True)
copyfile(sdk / "LICENSE.txt", dest / "SDL3-LICENSE.txt")
copyfile(root / "LICENSE", dest / "LICENSE")
copyfile(root / "licenses/third-party.txt", dest / "THIRD-PARTY.txt")

