# 构建与试玩

在 Windows x64 项目根目录操作。将自己已解密的[美版卡带本体](../architecture/be4e.md)放在 `local/dumped/` 下，命名为 `Kirby's Extra Epic Yarn.cci` 或 `Kirby's Extra Epic Yarn.3ds`，不叠加更新包。生成、打包和回放脚本优先选取 `.cci`。

## 首次构建

需要 Visual Studio 的 MSVC x64 和 Windows SDK、CMake 3.24+、Ninja、Python 3、Rust MSVC 与 Cargo。脚本会准备 SDL3 3.4.16、Dear ImGui 1.92.5 和 nlohmann/json 3.12.0，首次下载依赖需要联网。

```powershell
.\scripts\windows\generate.cmd
.\scripts\windows\build-module.cmd
.\scripts\windows\build.cmd
```

三步依次生成 C、编译 `be4e.dll`、编译 `KEY-3DS.exe`。ARM11 解释器由 C++ 编译并静态链接到宿主。仅生成游戏代码时需要 Rust 和 Cargo。使用当前 ABI 的 `be4e.dll` 可直接复用，只需执行最后一步。早期 ABI 8 模块需重新生成并编译。

## 一键打包

在 Windows x64 项目根目录运行 [package.cmd](../../scripts/windows/package.cmd)。

```powershell
.\scripts\windows\package.cmd
```

脚本会在缺少 `lookup.c` 时生成游戏代码，增量构建模块和宿主，执行解释器测试。随后[打包程序](../../scripts/package.py)将程序、游戏模块、SDL3、VC++ x64 运行库、卡带镜像、说明和许可放入 `build/package/KEY-3DS-win64.zip`。校验 ZIP 内容后才替换旧包。包内包含个人卡带镜像和生成的游戏代码，请仅供自己使用。

完整解压到可写目录，双击 `KEY-3DS/KEY-3DS.exe`。目标电脑需要 Windows x64 和支持 Vulkan 的显卡驱动。存档位于包内 `data/state/`，回退日志位于 `data/arm-misses.tsv`。脚本不会打包原有存档和设置，更新前请备份解压目录中的 `data/`。便携版默认读取 EXE 同目录的 `game.cci` 或 `game.3ds`，配置位于 `data/settings.json`。

## 试玩

双击 `build/bin/KEY-3DS.exe`，或运行根目录的 [Play.cmd](../../Play.cmd)。两种入口都无需 PowerShell。方向键移动，WASD 控制摇杆，K / J / I / U 对应 A / B / X / Y，Q / E 对应 L / R。Enter 开始，Backspace 选择，鼠标点击下屏，F11 切换全屏。

Esc 打开设置。用鼠标或 Q / E 切换基本、图形、双屏、按键四页。方向键选择和调整，Enter 确认，S 保存，D 放弃未保存的更改，Esc 保存并关闭。绑定时 Esc 取消，Del 清除选中的绑定，R 恢复默认按键。菜单打开时游戏继续运行，菜单输入不会传给游戏。

存档位于 `local/run/play/state/games/00040000001d1e00/save/`。[自动回放](../testing/README.md)使用独立目录。

## 配置文件

本机构建直接启动时读取 `local/run/play/settings.json`。如果文件不存在，程序会使用默认值创建 JSON。修改配置前请关闭游戏，保存时使用 UTF-8。

配置分为 `game`（游戏）、`interface`（界面）、`graphics`（图形）、`screens`（双屏与场景布局）、`audio`（声音）、`network`（联机）、`keyboard`（键盘）和 `gamepad`（手柄）。以下片段展示常用选项。

```json
{
    "game": {
        "rom": "../../local/dumped/Kirby's Extra Epic Yarn.3ds"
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

`game.rom` 支持绝对路径或相对 EXE 的路径。Windows 路径可用正斜杠，如 `D:/Games/BE4E.3ds`。也可通过 `KEY-3DS.exe --play <镜像路径>` 指定镜像，沿用命令行的用户目录和环境变量覆盖行为。

内部分辨率可选 1 至 4 倍。提高倍率不会增加原始贴图的细节。GPU 渲染时，可通过“上屏锐化”增强布纹和线条的对比度，范围为 0 至 100，设为 0 关闭。下屏和设置菜单不受影响。

## 目录分工

| 目录 | 内容 |
| --- | --- |
| `build/bin/` | EXE、SDL3、许可和 `modules/be4e.dll` |
| `build/host/`、`build/module/` | 宿主和模块的 CMake、Ninja 中间文件 |
| `build/deps/`、`build/tools/` | 依赖下载、SDL3 SDK 和 Rust 工具构建产物 |
| `build/package/` | 私人便携版压缩包 |
| `local/dumped/`、`local/game/` | 私人镜像、提取数据和生成的游戏源码 |
| `local/run/` | 试玩设置、存档、回放日志和截图 |
