# Repository Guidelines

## 项目结构与模块职责

- `src/` 存放 C++20 宿主代码，入口为 `src/app/main.cpp`。`frontend/` 负责窗口和输入，`video/` 负责渲染，`hle/` 实现系统服务。
- `include/` 定义宿主和游戏模块共用的 ABI。`module/` 将生成的 C17 代码编译并链接为 `be4e.dll`。修改 ABI 后需同时重建宿主和模块。
- `tools/ctrx/` 提取卡带数据，`tools/recomp/` 负责静态重编译。调整代码生成逻辑时，修改重编译器并重新生成 `local/game/` 下的文件。
- `local/` 存放私人镜像、生成代码、存档、截图和日志，`build/` 存放构建产物。两个目录均不提交到 Git。修改文档时遵循 [docs/AGENTS.md](docs/AGENTS.md)。

## 构建与运行

在 Windows x64 上安装 MSVC、Windows SDK、CMake 3.24+、Ninja、Python 3、Rust MSVC 工具链和 Cargo。在项目根目录打开 PowerShell。

将自己导出的已解密美版 BE4E 卡带镜像放到 `local/dumped/Kirby's Extra Epic Yarn.cci` 或同名 `.3ds`，不叠加更新包。运行时仍需从镜像读取游戏资源。

```powershell
.\scripts\windows\generate.cmd      # 提取游戏程序并生成 C 代码
.\scripts\windows\build-module.cmd  # 编译游戏模块 be4e.dll
.\scripts\windows\build.cmd         # 编译 SDL3 宿主
.\build\bin\KEY-3DS.exe             # 读取 settings.json 并启动游戏
```

只修改宿主时，重新运行 `build.cmd` 即可。新增宿主源文件后，更新 `src/CMakeLists.txt`。本机构建首次直接启动时会创建 `local/run/play/settings.json`。

## 代码风格与命名

使用 4 个空格缩进。函数和变量采用 `snake_case`，类型采用 `PascalCase`。用 `cargo fmt --all -- --check` 检查 Rust 格式，`rustfmt.toml` 将行宽设为 120 列。文件换行符遵循 `.gitattributes`。

## 测试与验收

独立 C++ 测试放在 `tests/<模块>/<功能>.cpp`，可执行目标命名为 `<功能>_test`，CMake 检查目标命名为 `check_<功能>`。构建宿主后，可运行以下检查，无需卡带镜像。

```powershell
cmd.exe /d /c "call scripts\windows\msvc.cmd && cmake --build build\host --target check_fallback check_texture check_osd"
```

- 修改启动流程后，运行 `.\tests\replay\run.ps1 -Mode check`，核对标题画面和下屏的 Begin 按钮。
- 修改输入、渲染或调度后，运行 `.\tests\replay\run.ps1 -Mode stage`。对比 `local/run/replay-*/frames/` 中的截图，确认角色移动、场景滚动和下屏 Treasures 栏显示正常。详见[测试与验收](docs/testing/README.md)。

## 提交与合并请求

每次提交聚焦一项改动。标题使用类型、可选模块名和简短中文描述，空一行后用一句话说明改动。

```text
feat(frontend): 添加游戏内 OSD 设置菜单

按 Esc 调整图形、双屏布局、音量和按键绑定，并可开启上屏帧率显示。
```

合并请求应说明行为变化、已执行的测试和未验证的部分。有相关议题时附上链接。涉及画面变化时，注明检查过的场景及上下屏的显示结果。
