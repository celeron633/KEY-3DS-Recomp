# 构建与试玩

以下命令在项目根目录执行，未特别说明时适用于 Windows x64。使用自己导出的已解密[美版卡带本体](../architecture/be4e.md)，不叠加更新包。`--rom` 接受任意文件名的 `.cci` 或 `.3ds`，相对路径从当前工作目录解析。路径包含空格时保留双引号。

## Linux x86_64

WSL Debian 13 需要 WSLg 和 Vulkan 驱动。使用 Python 3.12 或更高版本。在已启用 trixie-backports 的 Debian 13 上，可用以下命令准备工具。重编译器需要 Rust 1.88 或更高版本，Debian 13 默认的 1.85 无法编译。

```sh
sudo apt-get update
sudo apt-get install -t trixie-backports rustc cargo
sudo apt-get install python3 clang cmake ninja-build pkg-config libssl-dev libfontconfig-dev \
    libfreetype-dev fonts-dejavu-core mesa-vulkan-drivers vulkan-tools libx11-dev libxext-dev \
    libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev libwayland-dev \
    libxkbcommon-dev libpulse-dev libasound2-dev libgl-dev libegl-dev libdrm-dev libgbm-dev libdecor-0-dev
vulkaninfo --summary
```

在 Debian 终端进入项目根目录，换成自己的镜像路径。脚本会下载并编译 SDL3，首次在 WSL 的 Windows 挂载盘上配置耗时较长。

```sh
python3 scripts/build.py --rom "/mnt/d/Games/BE4E.3ds"
python3 Play.py
```

Linux 的生成代码、宿主和游戏模块分别在 `build/linux/game/generated/`、`build/linux/bin/KEY-3DS` 和 `build/linux/bin/modules/be4e.so`。默认镜像路径、试玩数据和抓取文件位于 `build/linux/bin/` 下的 `rom.path`、`data/` 和 `captures/`，与 Windows 构建分开。增量构建可用 `python3 scripts/build.py host` 或 `python3 scripts/build.py module`。便携 ZIP 仅支持 Windows。

## 自动构建与发布

[Launcher 工作流](../../.github/workflows/launcher.yml)在推送到 `master`、推送 `v*` 标签、发布 Release 或手动触发时，分别在 Windows 和 Ubuntu 24.04 上运行安装器测试、无卡带构建和单文件自检。文件名中的 `xxxxx` 是检出提交的前 5 位哈希。

| 平台 | Release 附件 | 解压后的程序 |
| --- | --- | --- |
| Windows x64 | `KEY-3DS-Setup-xxxxx-win64.zip` | `KEY-3DS-Setup.exe`、`KEY-3DS-RecompLauncher.exe`、`KEY-3DS.exe` |
| Linux x86_64 | `KEY-3DS-Setup-xxxxx-linux-x86_64.tar.gz` | `KEY-3DS-Setup`、`KEY-3DS-RecompLauncher`、`KEY-3DS` |

在 Windows x64 或 Linux x86_64 项目根目录执行 `python scripts/build.py installer` 后，运行 `python tools/3rd-launcher/recomplauncher/release.py`，在 `build/package/` 生成不带提交哈希的公开包。Linux 使用 `python3`。公开包按文件清单打包，不含镜像、游戏模块、存档或个人设置。

手动安装请运行 `KEY-3DS-Setup`。使用第三方启动器时，参见 [RecompLauncher 接入说明](recomplauncher.md)。

从 Actions 下载 Linux 构件时，先解开外层 ZIP，再解开其中的 `.tar.gz` 以保留执行权限。从 Release 下载时只需解开 `.tar.gz`。

发布正式版或预发布版后，工作流会校验并上传附件，保留同名文件。只推送标签不会创建 Release。要补传旧版本，在 Actions → Launcher → Run workflow 中选择 `master`，填写已有 Release 的标签。工作流会检出该标签，当时尚未支持 Linux 安装器的版本只构建 Windows 包。标签留空时只生成 Actions 构件。

## Linux 图形安装器

**使用安装器**　在 Linux x86_64 图形会话中运行 `KEY-3DS-Setup`。下载后如果缺少执行权限，在文件所在目录执行 `chmod +x KEY-3DS-Setup`，再运行 `./KEY-3DS-Setup`。安装器内置宿主、SDL3、卡带提取器和重编译器，无需安装 Python 或 Rust。运行游戏仍需系统 Vulkan 驱动、字体、Fontconfig、FreeType 和 OpenSSL 3。

安装器使用系统 Clang、CMake 3.24 或更高版本、Ninja 和链接器。缺少工具时，桃色布贴会列出工具名。使用 Debian 或 Ubuntu 时，点击“复制命令”，在终端执行后回到安装器点击“重新检测”。安装器不会自动下载编译器或请求管理员权限。Debian 和 Ubuntu 可在终端运行以下命令。

```sh
sudo apt install build-essential clang cmake ninja-build
```

选择自己导出的已解密美版镜像，点击“安装游戏”。默认安装到 `~/Games/KEY-3DS/`。更新保留 `data/` 下的设置和存档。安装完成后点“启动游戏”，或在游戏目录执行 `./KEY-3DS`。桌面快捷方式使用 `.desktop` 文件，部分桌面环境需要手动允许启动。

**制作安装器**　在上述 Linux 源码构建环境中准备 Python 虚拟环境支持和共享库。以下命令适用于 WSL Debian 13 的系统 Python 3.13。在项目根目录执行，无需卡带。首次打包会在 `build/linux/installer-env/` 中安装 PySide6 和 PyInstaller。

```sh
sudo apt install python3-venv libpython3.13 libxcb-cursor0 libxkbcommon-x11-0 libxcb-icccm4 libxcb-keysyms1
python3 tests/installer/test_setup.py
python3 scripts/build.py installer
```

产物为 `build/package/KEY-3DS-Setup`。WSL Debian 13 已验证安装器自检、工具缺失提示和系统工具编译，安装后的游戏已显示标题及 Begin 按钮。其他发行版的系统库版本和桌面快捷方式行为尚未验证。

## 首次构建

预装 Python 3.12 或更高版本即可。首次构建需要联网，无需安装 Visual Studio、Windows SDK 或 rustup。[构建脚本](../../scripts/build.py)会按需准备依赖。也可以先在项目根目录运行以下命令，一次下载齐全，无需镜像。

```text
python scripts/bootstrap.py
```

[依赖清单](../../scripts/packages.json)固定各下载包的地址和 SHA-256。脚本将 LLVM-MinGW、CMake、Ninja、SDL3、Dear ImGui 和 nlohmann/json 放在 `build/tools/`。Rust GNU 工具链和 Cargo 位于 `build/tools/rust/`，使用 Rust 自带的链接器。Cargo 按 `Cargo.lock` 预取依赖到 `build/tools/cargo-home/`。环境变量只对本次运行及其子进程生效。只构建宿主或已有生成代码的模块时无需 Rust。

在 Windows x64 上已用仅含 Windows 系统目录的 PATH 验证宿主、模块、代码生成比对和独立测试。准备完成后，可离线执行构建命令。

```text
python scripts/build.py --rom "D:/Games/BE4E.3ds"
```

脚本校验解压后的程序，生成 C 代码，编译 `be4e.dll` 和 `KEY-3DS.exe`。ARM11 解释器由 C++ 编译并静态链接到宿主。镜像的绝对路径写入 `build/bin/rom.path`，运行时仍需从原文件读取资源。

也可以分步构建。只改宿主时执行最后一条即可。修改 ABI 后需重编模块和宿主。

```text
python scripts/build.py generate --rom "D:/Games/BE4E.3ds"
python scripts/build.py module
python scripts/build.py host
```

使用 `python scripts/build.py verify --rom "D:/Games/BE4E.3ds"` 可在临时目录重新生成 C 源码和头文件，逐个比对已有文件，不修改原有生成结果和镜像路径。

## Windows 图形安装器

在 Windows x64 项目根目录执行以下命令生成单文件安装器，无需卡带。脚本会在 `build/tools/installer-env/` 中安装 PySide6 和 PyInstaller，首次打包需联网。

```text
python scripts/build.py installer
```

双击 `build/package/KEY-3DS-Setup.exe`，界面默认英文，右上角可切换简体中文。选择自己导出的已解密美版 `.cci` 或 `.3ds` 文件。默认输出框为 `%USERPROFILE%\Games`，游戏写入其下的 `KEY-3DS` 子目录。若该目录本身已是游戏目录，则原地更新。手动选择其他空目录或已有的 KEY-3DS 目录时，游戏直接安装到所选位置。更新前请关闭游戏。安装器先检查解密状态和 Title ID，再校验解压后的程序哈希。失败时会展开日志，可复制编译输出和错误详情。

制作安装器时，C++ 宿主已编译为 `KEY-3DS.exe`。安装器内置宿主、`ctrx.exe`、`recomp.exe` 和模块所需的两个 C 文件、两个头文件及 CMake 配置，不含卡带、生成代码或 `be4e.dll`。安装时在本机从卡带生成 C 代码并编译游戏模块，结束后清理中间文件。目标电脑无需安装 Python、Rust 或 VS。首次安装会联网下载并校验 LLVM-MinGW、CMake 和 Ninja，缓存在 `%LOCALAPPDATA%/KEY-3DS-Setup/build/tools/`。后续安装可复用缓存。

“创建桌面快捷方式”默认勾选，安装成功后会在当前用户的桌面创建指向游戏程序的 `KEY-3DS.lnk`。取消勾选会保留已有快捷方式。安装完成后，可点击“启动游戏”或从游戏目录运行 `KEY-3DS.exe`。目录中只写入运行程序、游戏模块、SDL3、卡带副本、说明和许可。更新保留整个 `data/`，包括存档和设置。若旧设置指定了 `game.rom`，游戏仍优先读取该路径。输出目录包含个人镜像和游戏代码，请仅供本人使用。

使用 `python tests/installer/test_setup.py` 可在 Windows x64 上检查镜像识别、目录冲突、更新和失败回滚，无需真实镜像。

## 一键打包

```text
python scripts/build.py package --rom "D:/Games/BE4E.3ds"
```

脚本从指定镜像生成代码，增量构建模块和宿主，执行解释器测试。随后[打包程序](../../scripts/package.py)将程序、游戏模块、SDL3、卡带镜像、说明和许可放入 `build/package/KEY-3DS-win64.zip`。校验 ZIP 内容后才替换旧包。包内包含个人卡带镜像和生成的游戏代码，请仅供自己使用。

完整解压到可写目录，双击 `KEY-3DS/KEY-3DS.exe`。目标电脑需要 Windows x64 和支持 Vulkan 的显卡驱动。存档位于包内 `data/state/`，回退日志位于 `data/arm-misses.tsv`。脚本不会打包原有存档和设置，更新前请备份解压目录中的 `data/`。便携版默认读取 EXE 同目录的 `game.cci` 或 `game.3ds`，配置位于 `data/settings.json`。

## 试玩

双击 `build/bin/KEY-3DS.exe`，或在根目录运行 [python Play.py](../../Play.py)。方向键移动，WASD 控制摇杆，K / J / I / U 对应 A / B / X / Y，Q / E 对应 L / R。Enter 开始，Backspace 选择，鼠标点击下屏，F11 切换全屏。

Esc 打开设置。用鼠标或 Q / E 切换基本、图形、双屏、按键四页。方向键选择和调整，Enter 确认，S 保存，D 放弃未保存的更改，Esc 保存并关闭。绑定时 Esc 取消，Del 清除选中的绑定，R 恢复默认按键。菜单打开时游戏继续运行，菜单输入不会传给游戏。

存档位于 `build/bin/data/state/games/00040000001d1e00/save/`。[自动回放](../testing/README.md)使用独立目录。

听到音乐跳段时，按 F12 保存近期[音频日志](../testing/README.md#排查偶发的音乐跳段)和截图。抓取文件保存在 EXE 旁的 `captures/`，与启动时的工作目录无关。

## 配置文件

本机构建直接启动时读取 `build/bin/data/settings.json`。如果文件不存在，程序会使用默认值创建 JSON。修改配置前请关闭游戏，保存时使用 UTF-8。

配置分为 `game`（游戏）、`interface`（界面）、`graphics`（图形）、`screens`（双屏与场景布局）、`audio`（声音）、`network`（联机）、`keyboard`（键盘）和 `gamepad`（手柄）。以下片段展示常用选项。

```json
{
    "game": {
        "rom": "D:/Games/BE4E.3ds"
    },
    "interface": {
        "show_fps": true
    },
    "graphics": {
        "resolution": 2,
        "sharpness": 40
    }
}
```

`game.rom` 支持绝对路径或相对 EXE 的路径。非空时优先使用该值，清空后恢复构建时记录的路径。旧版配置中如已保存镜像路径，换镜像时请同步检查该项。也可通过 `KEY-3DS.exe --play <镜像路径>` 指定镜像，沿用命令行的用户目录和环境变量覆盖行为。

内部分辨率可选 1 至 4 倍。提高倍率不会增加原始贴图的细节。GPU 渲染时，可通过“上屏锐化”增强布纹和线条的对比度，范围为 0 至 100，设为 0 关闭。下屏和设置菜单不受影响。

## 目录分工

`local/` 仅用于分析数据和参考仓库。构建工具、生成代码、试玩、测试和日志都使用独立路径。清理 `build/` 前，请备份 `build/bin/data/` 中的存档和设置、要保留的抓取文件，以及自行放入该目录的镜像。

从旧版升级时，关闭游戏，将旧试玩目录中的 `settings.json`、`console_id` 和 `state/` 复制到 `build/bin/data/`。已有存档时先备份，避免覆盖。若移动过镜像，请同步更新 `game.rom` 或清空该值以使用 `rom.path`。首次使用新目录构建游戏模块前，重新运行生成命令。

| 目录 | 内容 |
| --- | --- |
| `build/bin/` | EXE、`rom.path`、SDL3、许可和 `modules/be4e.dll` |
| `build/llvm/host/`、`build/llvm/module/` | LLVM-MinGW 宿主和模块的 CMake、Ninja 中间文件 |
| `build/tools/` | 编译工具链、第三方库、Cargo 缓存和 Rust 工具构建产物 |
| `build/package/` | 私人便携版压缩包 |
| `build/game/` | 提取数据和生成的游戏源码 |
| `build/bin/data/` | 试玩设置、存档、主机标识和 ARM 回退记录 |
| `build/bin/captures/` | F12 截图与诊断日志、Shift+F12 连拍 |
| `build/run/` | 自动回放和菜单测试的隔离数据、截图及日志 |
