# RecompLauncher 接入说明

在 RecompLauncher 的 Easy Setup 中选择自己导出的已解密美版 BE4E 镜像（`.cci` 或 `.3ds`），不叠加更新包。**请保留原镜像**，每次点击 Play 时游戏都会读取它。

## 首次准备与启动

[公开发布包](README.md#自动构建与发布)的根目录包含 [recomplauncher.json](../../tools/3rd-launcher/recomplauncher/recomplauncher.json)。RecompLauncher 按清单检查美版 Title ID `00040000001D1E00`，再调用 [KEY-3DS-RecompLauncher](../../tools/3rd-launcher/recomplauncher/prepare.py) 校验镜像和游戏代码，复用图形安装器的编译流程生成模块。

| 平台 | 编译工具 | 生成的模块 |
| --- | --- | --- |
| Windows x64 | 首次联网下载并校验，缓存到 `recompdata/cache/tools/` | `modules/be4e.dll` |
| Linux x86_64 | 系统提供的 Clang、CMake 3.24+ 和 Ninja | `modules/be4e.so` |

准备完成后，Play 将镜像路径作为命令行参数传给 `KEY-3DS`，直接进入游戏。手动安装时才需要运行 `KEY-3DS-Setup`。

## 配置与存档

RecompLauncher 启动游戏时将 `KEY3DS_HOME` 设为 `{data}`，将 `KEY3DS_STATE_DIR` 设为 `{data}/state`。`{data}` 对应安装目录下的 `recompdata/`。手动安装使用独立的 `data/`，两边的设置和存档不会自动互通。

| 相对安装目录的路径 | 用途 |
| --- | --- |
| `recompdata/settings.json` | 启动器和游戏内 Esc 菜单共用的配置 |
| `recompdata/state/` | 存档和模拟系统数据，也是清单声明的备份范围 |
| `recompdata/mods/` | 游戏模组 |
| `captures/` | F12 截图和音频日志 |

## 验证范围

本地按清单中的参数和环境变量模拟启动器调用。两端均进入标题画面并在 `recompdata/state/` 创建存档目录。

- Windows x64 复用已缓存的编译工具生成并加载 `be4e.dll`。
- WSL Debian 13 x86_64 使用系统 Clang 生成并加载 `be4e.so`。

尚未在 RecompLauncher 客户端内验证安装、设置写回和云存档。
