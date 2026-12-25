# KEY-3DS-Recomp

[English](README.md) · **简体中文**

将 Nintendo 3DS 美版《毛线卡比》（Kirby's Extra Epic Yarn）静态重编译到 PC。构建工具从你的卡带镜像生成本机游戏模块，C++ 运行时负责双屏显示、输入、音频和存档。

**当前进度**　Windows x64 已在 Vulkan 2× 下从冷启动进入第一关 Patch Castle 普通模式，并验证角色移动。[WSL Debian 13 x86_64](docs/build/README.md#linux-x86_64) 已用 Vulkan 软件渲染进入同一关卡并验证移动。完整通关、退出后重读存档和实际音频输出仍待验证。

## 游戏截图

| 标题画面 | 城堡入口 | 第一关 Patch Castle |
| :---: | :---: | :---: |
| [![上屏显示游戏标题，下屏显示 Begin 按钮](assets/screenshots/title.png)](assets/screenshots/title.png) | [![卡比与毛线王子在城堡门前对话](assets/screenshots/castle-entrance.png)](assets/screenshots/castle-entrance.png) | [![上屏显示跳跃提示，下屏显示 Treasures 栏](assets/screenshots/patch-castle.png)](assets/screenshots/patch-castle.png) |

## 快速开始

使用 [RecompLauncher](https://recomplauncher.com/) 时，在 Easy Setup 选择已解密、未叠加更新的美版 BE4E 镜像（.cci 或 .3ds）。每次启动都会读取原镜像，请保留文件。启动器和游戏内 Esc 菜单共用 `recompdata/settings.json`，手动安装使用独立的 `data/` 目录。

在 Linux x86_64 上，解压 [Release 中的 Linux 安装包](docs/build/README.md#自动构建与发布)，运行 [KEY-3DS-Setup](docs/build/README.md#linux-图形安装器)，按提示安装缺少的系统编译工具，选择镜像即可安装。制作安装器使用 `python3 scripts/build.py installer`。

在 Windows x64 上制作图形安装器时，用 Python 3.12 或更高版本在项目根目录运行 `python scripts/build.py installer` 生成 `build/package/KEY-3DS-Setup.exe`。[GitHub Actions](.github/workflows/launcher.yml) 可在没有镜像的情况下构建并验证两个平台的安装器。双击后选择已解密的美版卡带和输出目录。详见[图形安装器](docs/build/README.md#windows-图形安装器)。

已有本机构建时，双击 `build/bin/KEY-3DS.exe` 即可试玩。首次构建请按以下步骤操作。

### 1. 准备卡带镜像

使用自己导出的已解密美版卡带镜像（`CTR-P-BE4E`），不叠加更新包。核对[版本与指纹](docs/architecture/be4e.md)后，保留原来的文件名和位置即可。支持 `.cci` 和 `.3ds`。

### 2. 安装构建工具

Windows x64 只需预装 Python 3.12 或更高版本。首次构建会联网下载 LLVM-MinGW、CMake、Ninja、Rust GNU、Cargo 和所需库到 `build/tools/`，无需安装 Visual Studio 或 Windows SDK。也可以在项目根目录运行 `python scripts/bootstrap.py`，提前下载全部依赖，无需镜像。

### 3. 构建与启动

在项目根目录运行以下命令，将示例路径换成你的镜像路径。相对路径从执行命令的目录算起。

```text
python scripts/build.py --rom "D:/Games/BE4E.3ds"
build\bin\KEY-3DS.exe
```

脚本会提取程序、生成 C 代码，并编译游戏模块和宿主。运行时仍需读取镜像中的游戏资源，请保留原文件。仓库不包含卡带镜像、生成的游戏代码或游戏 DLL。

### 4. 打包便携版

```text
python scripts/build.py package --rom "D:/Games/BE4E.3ds"
```

完整解压 `build/package/KEY-3DS-win64.zip` 后双击包内的 `KEY-3DS.exe`。ZIP 包含个人卡带镜像和游戏模块，仅供本人使用。已有存档和设置不会打包。详见[打包说明](docs/build/README.md#一键打包)。

## 默认操作

| 3DS 操作 | 键盘 / 鼠标 |
| --- | --- |
| 十字键 / 滑动摇杆 | 方向键 / WASD |
| A / B / X / Y | K / J / I / U |
| L / R · ZL / ZR | Q / E · 1 / 3 |
| Start / Select | Enter / Backspace |
| 触摸下屏 | 鼠标左键 |
| 切换全屏 | F11 |
| 游戏内设置 | Esc |

按 Esc 打开菜单，Q / E 翻页，方向键选择和调整，Enter 确认。S 保存，D 放弃未保存的修改，Esc 保存并关闭。菜单打开时游戏继续运行。可在「基本」页开启帧率显示。

首次直接启动会创建 `build/bin/data/settings.json`，内部分辨率默认为 2×。默认使用构建时传入的镜像。[配置文件](docs/build/README.md#配置文件)中的 `game.rom` 优先级更高，支持绝对路径或相对 EXE 的路径。若旧配置仍指向原镜像，清空该值即可跟随构建路径。

试玩存档位于 `build/bin/data/state/games/00040000001d1e00/save/`。自动回放使用独立的存档目录。按 F12 会将截图和近期音频日志保存到 EXE 旁的 `captures/`。

## 自检与开发

在项目根目录运行 `python tests/replay/run.py check` 可检查标题画面（600 帧），运行 `python tests/replay/run.py stage` 可回放至第一关（8,300 帧）。日志和截图保存在 `build/run/replay-*/`。

游戏运行时查不到已重编译的函数入口，会自动使用 [ARM11 解释器](docs/architecture/README.md#arm-和-thumb-回退)。正常试玩时，首次遇到遗漏会创建 `build/bin/data/arm-misses.tsv`，记录地址、指令集和返回位置。

[构建说明](docs/build/README.md) · [运行时架构](docs/architecture/README.md) · [C++ 文件索引](docs/development/README.md) · [测试记录](docs/testing/README.md) · [文档首页](docs/README.md)

## 许可与致谢

本项目派生自 [Clockwork](https://github.com/watchmakerers/clockwork/tree/118cdcaee63d2f79b1ee36e2908eb8911e776f04)，采用 [GPL-3.0-only](LICENSE)。上游版权声明与许可见[第三方声明](licenses/third-party.txt)。
