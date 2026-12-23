# 回放与验收

在 Windows x64 项目根目录使用 PowerShell。自检通过[回放脚本](../../tests/replay/run.ps1)运行，截图和日志位于 `local/run/replay-*/`。

```powershell
.\tests\replay\run.ps1 -Mode check   # 600 帧，核对标题和 Begin 按钮
.\tests\replay\run.ps1 -Mode stage   # 8,300 帧，进入 Patch Castle 并向右移动
```

脚本检查进程退出码、Vulkan、39,940 个函数、共享字体和末帧文件。还需核对上屏角色位移、场景滚动和下屏 Treasures 栏。回放使用虚拟音频设备，未验证真实音频输出。

回放默认开启 `KEY3DS_FPS=1`。每 300 次 VBlank 按实际经过时间统计一次。脚本还会检查双屏都有绘制，并检查最后一个窗口的上屏帧率是否大于 0 且不超过 35，防止把下屏重复计入。此上限只用于发现误计，不代表流畅度达标。

- `fps` 按上屏传输次数计算。正常游戏每两个 VBlank 更新一次，约 29.91 FPS。`top transfer intervals` 给出相邻上屏传输完成间隔的中位数、P95、P99 和最大值，单位为毫秒。启动和切场景需与稳定游玩分开看。
- `host ms/s` 是每秒内宿主处理各阶段的累计毫秒数。命令处理已包含准备和顶点阶段，另列批次刷新、显示传输和内存填充。GPU 提交是异步的，这些值不包含完整的显卡执行时间，也不能用于判定显示器实际刷新率。

2026-12-23，Windows x64、RTX 3060、Vulkan 2× 两项均通过。[标题](../../local/run/replay-20261223-140301-757/frames/scene_0.png) · [关卡起点](../../local/run/replay-20261223-140245-368/frames/scene_76.png) · [向右移动后](../../local/run/replay-20261223-140245-368/frames/scene_82.png) · [日志](../../local/run/replay-20261223-140245-368/boot.log)

## 游戏内设置

Windows x64 构建宿主后，在根目录运行以下命令。测试使用隐藏窗口和独立配置，无需镜像。它检查菜单输入、保存与撤销、按键交换、配置重读和画布恢复。检查 `local/run/osd-test/` 中的截图，确认竖排与横向窗口都能完整显示菜单。

```powershell
cmd.exe /d /c "call scripts\windows\msvc.cmd && cmake --build build\host --target check_osd"
```

2026-12-23，Windows x64 菜单测试通过，已检查[竖排基本页](../../local/run/osd-test/basic.png)和[横向图形页](../../local/run/osd-test/graphics.png)。键盘和手柄事件由测试程序生成，未用实体手柄验收。集成菜单后的 8,300 帧回放进入 Patch Castle，确认[起点](../../local/run/replay-20261223-152531-542/frames/scene_76.png)和[移动后](../../local/run/replay-20261223-152531-542/frames/scene_82.png)的位置发生变化。

## ETC 纹理解码

在 Windows x64 项目根目录构建宿主后，用 PowerShell 运行以下检查。测试用固定种子生成 ETC1 和 ETC1A4 纹理，覆盖单列和多列 8×8 图块，要求批量解码的每个 RGBA 像素与软件逐点采样一致。2026-12-23 已通过。

```powershell
cmd.exe /d /c "call scripts\windows\msvc.cmd && cmake --build build\host --target check_texture"
```

## ARM 解释器回退

在 Windows x64 项目根目录构建宿主后，用 PowerShell 运行以下检查。

```powershell
cmd.exe /d /c "call scripts\windows\msvc.cmd && cmake --build build\host --target check_fallback"
$env:KEY3DS_INTERPRET_ENTRY='1'
try { .\tests\replay\run.ps1 -Mode check } finally { Remove-Item Env:KEY3DS_INTERPRET_ENTRY }
```

[专项测试](../../tests/cpu/fallback.cpp)使用合成指令和模拟函数表。检查普通查表、ARM 与 Thumb 互调、系统调用、寄存器、尾调用、手动设置 LR、日志去重，以及越界、未对齐取指、跨页访问、未定义指令和死循环的退出诊断。第二条检查强制入口 `0x00100000` 使用解释器，要求回放到标题画面，并在回放目录的 `data/arm-misses.tsv` 中看到 `test` 记录。

2026-12-23，Windows x64 的 C++ 解释器专项测试通过，覆盖算术标志、带符号加载、独占读写、单精度和双精度运算及 Thumb 长调用。默认配置的 8,300 帧回放进入 Patch Castle 并确认角色向右移动，期间未发现真实遗漏。[关卡起点](../../local/run/replay-20261223-143622-824/frames/scene_76.png) · [向右移动后](../../local/run/replay-20261223-143622-824/frames/scene_82.png)

## 便携包

2026-12-23，新版 ZIP 校验通过。在 Windows x64 上将便携包解压到含中文和空格的目录，将 PATH 限定为 Windows 和 System32，从其他工作目录无参数启动 EXE。[便携版](../../local/run/osd-portable/title_0.png)和[本机构建](../../local/run/osd-final/title_0.png)均到达 600 帧标题画面，分别创建了各自的配置。测试使用隐藏窗口和虚拟音频设备。

2026-12-23，在 Windows x64 上执行[一键打包](../build/README.md#一键打包)，ZIP 校验通过。解压到含中文和空格的独立目录，将测试进程的 PATH 限定为 Windows 和 System32，设置 `KEY3DS_INTERPRET_ENTRY=1` 后在解压目录内执行旧版便携包的标题自检。验证了包内 DLL 加载、共享字体、回退日志和 600 帧标题画面。尚未在另一台电脑上验证。
