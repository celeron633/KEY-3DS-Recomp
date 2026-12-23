# KEY-3DS-Recomp

**简体中文** · [English](README.en.md)

将 Nintendo 3DS 美版《毛线卡比》（Kirby's Extra Epic Yarn）静态重编译到 PC。构建工具从你的卡带镜像生成本机游戏模块，C++ 运行时负责双屏显示、输入、音频和存档。

**当前进度**　Windows x64 已在 Vulkan 2× 下从冷启动进入第一关 Patch Castle 普通模式，并验证角色移动。完整通关、退出后重读存档、实际音频输出和 Linux 支持仍待验证。

## 快速开始

已有本机构建时，双击 `build/bin/KEY-3DS.exe` 即可试玩。首次构建请按以下步骤操作。

### 1. 准备卡带镜像

使用自己导出的已解密美版卡带镜像（`CTR-P-BE4E`），不叠加更新包。核对[版本与指纹](docs/architecture/be4e.md)后，将文件放在以下任一路径。两者都有时默认优先使用 `.cci`。

```text
local/dumped/Kirby's Extra Epic Yarn.cci
local/dumped/Kirby's Extra Epic Yarn.3ds
```

### 2. 安装构建工具

安装 Visual Studio 的 MSVC x64 工具和 Windows SDK，以及 CMake 3.24+、Ninja、Python 3、Rust MSVC 和 Cargo。脚本会自动准备 SDL3、Dear ImGui 和 nlohmann/json，首次下载依赖需要联网。

### 3. 构建与启动

在项目根目录打开 PowerShell，依次执行以下命令。

```powershell
.\scripts\windows\generate.cmd       # 提取程序并生成 C 代码
.\scripts\windows\build-module.cmd   # 编译游戏模块 be4e.dll
.\scripts\windows\build.cmd          # 编译运行时 KEY-3DS.exe
.\build\bin\KEY-3DS.exe
```

启动时仍需读取镜像中的游戏资源，请保留原文件。仓库不包含卡带镜像、生成的游戏代码或游戏 DLL。

### 4. 打包便携版

运行 [scripts/windows/package.cmd](scripts/windows/package.cmd) 可生成 `build/package/KEY-3DS-win64.zip`。完整解压后双击包内的 `KEY-3DS.exe`。ZIP 包含个人卡带镜像和游戏模块，仅供本人使用。已有存档和设置不会打包。详见[打包说明](docs/build/README.md#一键打包)。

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

首次直接启动会创建 `local/run/play/settings.json`。配置[按功能分组](docs/build/README.md#配置文件)，`game.rom` 支持绝对路径或相对 EXE 的路径，`graphics.resolution` 默认为 2×。启动无需 PowerShell，根目录的 [Play.cmd](Play.cmd) 仅转发给 EXE。

试玩存档位于 `local/run/play/state/games/00040000001d1e00/save/`。自动回放使用独立的存档目录。

## 自检与开发

在项目根目录运行 `.\tests\replay\run.ps1 -Mode check` 可检查标题画面（600 帧），运行 `.\tests\replay\run.ps1 -Mode stage` 可回放至第一关（8,300 帧）。日志和截图保存在 `local/run/replay-*/`。

游戏运行时查不到已重编译的函数入口，会自动使用 [ARM11 解释器](docs/architecture/README.md#arm-和-thumb-回退)。正常试玩时，首次遇到遗漏会创建 `local/run/play/arm-misses.tsv`，记录地址、指令集和返回位置。

[构建说明](docs/build/README.md) · [运行时架构](docs/architecture/README.md) · [C++ 文件索引](docs/development/README.md) · [测试记录](docs/testing/README.md) · [文档首页](docs/README.md)

## 许可与致谢

本项目派生自 [Clockwork](https://github.com/watchmakerers/clockwork/tree/118cdcaee63d2f79b1ee36e2908eb8911e776f04)，采用 [GPL-3.0-only](LICENSE)。上游版权声明与许可见[第三方声明](licenses/third-party.txt)。
