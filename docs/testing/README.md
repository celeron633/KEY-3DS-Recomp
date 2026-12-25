# 回放与验收

在 Windows x64 或 Linux x86_64 项目根目录运行[回放脚本](../../tests/replay/run.py)。脚本默认使用构建时记录的镜像，可追加 `--rom "D:/Games/BE4E.3ds"` 临时指定其他路径。截图和日志位于 `build/run/replay-*/`。

```text
python tests/replay/run.py check
python tests/replay/run.py stage
```

Linux 在项目根目录用 `python3 scripts/build.py check` 运行独立测试。OSD 测试用 SDL 虚拟视频驱动检查窗口缩放和菜单像素。运行上述回放时把 `python` 换成 `python3`，需要图形会话和 Vulkan，不能使用虚拟视频驱动。

`check` 在 Windows 第 600 帧、Linux 第 1,000 帧抓图，核对标题和 Begin 按钮。`stage` 回放 8,300 帧，进入 Patch Castle 并向右移动。脚本检查进程退出码、Vulkan、39,940 个函数、共享字体和末帧文件。还需核对上屏角色位移、场景滚动和下屏 Treasures 栏。回放使用虚拟音频设备，未验证真实音频输出。

回放默认开启 `KEY3DS_FPS=1`。每 300 次 VBlank 按实际经过时间统计一次。脚本还会检查双屏都有绘制，并检查最后一个窗口的上屏帧率是否大于 0 且不超过 35，防止把下屏重复计入。此上限只用于发现误计，不代表流畅度达标。

- `fps` 按上屏传输次数计算。正常游戏每两个 VBlank 更新一次，约 29.91 FPS。`top transfer intervals` 给出相邻上屏传输完成间隔的中位数、P95、P99 和最大值，单位为毫秒。启动和切场景需与稳定游玩分开看。
- `host ms/s` 是每秒内宿主处理各阶段的累计毫秒数。命令处理已包含准备和顶点阶段，另列批次刷新、显示传输和内存填充。GPU 提交是异步的，这些值不包含完整的显卡执行时间，也不能用于判定显示器实际刷新率。

2026-12-23，Windows x64、RTX 3060、Vulkan 2× 两项均通过。[标题](../../build/run/replay-20261223-140301-757/frames/scene_0.png) · [关卡起点](../../build/run/replay-20261223-140245-368/frames/scene_76.png) · [向右移动后](../../build/run/replay-20261223-140245-368/frames/scene_82.png) · [日志](../../build/run/replay-20261223-140245-368/boot.log)

2026-12-25，Windows x64、RTX 3060、Vulkan 2× 复测通过。上屏角色向右移动，背景滚动，下屏显示 Patch Castle 和 Treasures。

2026-12-25，WSL Debian 13 x86_64、Mesa 25.0.7 llvmpipe、Vulkan 2× 已验证标题、Begin 按钮和第一关移动。开启 `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` 后完成 8,300 帧回放，未报告校验错误。软件渲染时过场和对话结束时间会变化，需对照进入关卡前后的截图，确认末帧已离开 Quilty Square。尚未验证 Linux 硬件加速。

## 排查偶发的音乐跳段

Windows x64 本机构建可直接双击 EXE 试玩。听到异常后，在游戏画面按一次 F12，看到保存提示后记下文件名。程序将最近 8,192 条音频事件写入 `build/bin/captures/*_audio.txt`，同名前缀的 PNG 用于定位场景。正常关窗不会保存音频日志，请在退出前按 F12。本机构建和便携版都以 EXE 所在目录为准，切换工作目录、指定镜像或设置 `KEY3DS_HOME` 不改变 `captures/` 的位置。Shift+F12 连拍也写入此目录。设置了 `KEY3DS_NO_RECENT` 时不保留记录。

日志首列是启动后的秒数，与同次捕获的 `*_recent.txt` 共用时间基准。先看 `capture` 前几秒的事件。

- `v0` 至 `v23` 是音源编号。对照同一路的 `enqueue`（入队）、`play`（取出播放）、`loop`（循环）和 `end`（队列耗尽）。`config` 记录游戏发出的重置、清队和启停等指令，以及变更前的播放位置。短音效结束、音频块从位置 0 开始都可能正常。
- 流式音乐会复用内存地址。用同一次运行中 `play` 的 `pcm` 值比较解码后的音频块，再结合 `pos`、`len` 和播放时间判断是否重复。日志只存摘要，不含音频样本。
- `romfs` 记录每次请求 16 KiB 或耗时至少 2 毫秒的镜像读取，可能包含其他资源。若两路音乐同时出现 `clear=1`，可检查之前的 `read_ms` 和随后读取的偏移是否连续。
- `dsp gap_ms` 表示相邻混音帧间隔达到 20 毫秒。`output underrun` 表示 SDL 队列已空，需要重新缓冲，`output drop` 表示队列超过上限，宿主丢弃了这批混音样本。这些事件影响整路输出。

双击无参数启动时会关闭独立控制台。在项目根目录已有的 CMD 中运行 `python Play.py` 可查看控制台输出。需要逐条查看 DSP 参数时，先运行 `set RECOMP_TRACE=dsp`，结束后用 `set RECOMP_TRACE=` 关闭。详细跟踪输出量大，可能影响时序。

2026-12-23，Windows x64 路径检查通过。从其他工作目录启动位于含中文和空格路径下的 EXE，通过回放控制命令 `capture` 触发 F12 的保存流程。确认 PNG、场景、绘制、线程、近期调用和音频记录都在 EXE 旁的 `captures/`。

2026-12-23，Windows x64、RTX 3060、Vulkan 2×、虚拟音频设备，使用同一套 `stage` 输入回放两次。进入 Patch Castle 后，第一次在启动后约 113 至 124 秒出现 8 组双声道清队，首组前后两路的播放块编号都从 11 跳到 21。[音频记录](../../build/run/replay-20261223-203024-652690/data/captures/137786_audio.txt)与[系统调用记录](../../build/run/replay-20261223-203024-652690/data/captures/137786_recent.txt)显示，每组之前都出现了约 4 至 5 毫秒的 `STRM100.dspadpcm.bcstm` 读取。[第二次回放](../../build/run/replay-20261223-203328-984694/data/captures/134792_audio.txt)在同一时段没有清队。两次均未打怪，尚未确认触发条件或实际听感。

2026-12-23，Windows x64 试玩的两次异常均来自同一首 `STRM101.dspadpcm.bcstm`。两路音源的解码摘要与镜像中的对应块一致，播放编号分别从 154 跳到 164、从 174 跳到 184。按每块 14,336 个样本、采样率 32,728 Hz 计算，每次少播约 3.94 秒。第一处紧跟一次 4.652 毫秒的读取，第二处前有 40.4 毫秒的 DSP 帧间隔。

在标题回放中临时延迟一次音乐读取，观察到同一游戏帧被重复通知，随后播放编号从 5 跳到 15。修正后，每个新提交的帧只回报一次状态，定时器追赶期间继续混音。虚拟音频设备下，分别延迟约 15 和 42 毫秒，前 16 块均连续播放。延迟注入只用于验证，未保留在试玩版本中。实际扬声器听感仍待复测。

## 无镜像检查

在项目根目录运行以下命令，构建宿主并执行 `check_fallback`、`check_alias`、`check_texture`、`check_osd`、`check_dsp_frames`、`check_file_io` 和 `check_save_store`。Linux 使用 `python3`。

```text
python scripts/build.py check
```

### DSP 音频帧

[音频帧测试](../../tests/audio/dsp_frames.cpp)用合成 PCM 数据模拟游戏暂时没有提交新帧的情况。要求混音跨过音频块边界后仍有连续输出，未读状态保持不变，不重复触发管道中断。下一帧只上报一次换块，并检查计数器回绕和 DSP 重置。2026-12-23，Windows x64 测试通过。

### 游戏内设置

测试使用隐藏窗口和独立配置，无需镜像。它检查菜单输入、保存与撤销、按键交换、配置重读和画布恢复。检查 `build/run/osd-test/` 中的截图，确认竖排与横向窗口都能完整显示菜单。

2026-12-23，Windows x64 菜单测试通过，已检查[竖排基本页](../../build/run/osd-test/basic.png)和[横向图形页](../../build/run/osd-test/graphics.png)。键盘和手柄事件由测试程序生成，未用实体手柄验收。集成菜单后的 8,300 帧回放进入 Patch Castle，确认[起点](../../build/run/replay-20261223-152531-542/frames/scene_76.png)和[移动后](../../build/run/replay-20261223-152531-542/frames/scene_82.png)的位置发生变化。

### ETC 纹理解码

测试用固定种子生成 ETC1 和 ETC1A4 纹理，覆盖单列和多列 8×8 图块，要求批量解码的每个 RGBA 像素与软件逐点采样一致。2026-12-23 已通过。

### ARM 解释器回退

[专项测试](../../tests/cpu/fallback.cpp)使用合成指令和模拟函数表。检查普通查表、ARM 与 Thumb 互调、系统调用、寄存器、尾调用、手动设置 LR、日志去重，以及越界、未对齐取指、跨页访问、未定义指令和死循环的退出诊断。还可在构建完成后用镜像执行以下额外回放，强制入口 `0x00100000` 使用解释器，要求回放到标题画面，并在回放目录的 `data/arm-misses.tsv` 中看到 `test` 记录。

```text
python tests/replay/run.py check --interpret-entry
```

2026-12-23，Windows x64 的 C++ 解释器专项测试通过，覆盖算术标志、带符号加载、独占读写、单精度和双精度运算及 Thumb 长调用。默认配置的 8,300 帧回放进入 Patch Castle 并确认角色向右移动，期间未发现真实遗漏。[关卡起点](../../build/run/replay-20261223-143622-824/frames/scene_76.png) · [向右移动后](../../build/run/replay-20261223-143622-824/frames/scene_82.png)

## 便携包

2026-12-23，新版 ZIP 校验通过。在 Windows x64 上将便携包解压到含中文和空格的目录，将 PATH 限定为 Windows 和 System32，从其他工作目录无参数启动 EXE。[便携版](../../build/run/osd-portable/title_0.png)和[本机构建](../../build/run/osd-final/title_0.png)均到达 600 帧标题画面，分别创建了各自的配置。测试使用隐藏窗口和虚拟音频设备。

2026-12-23，在 Windows x64 上执行[一键打包](../build/README.md#一键打包)，ZIP 校验通过。解压到含中文和空格的独立目录，将测试进程的 PATH 限定为 Windows 和 System32，设置 `KEY3DS_INTERPRET_ENTRY=1` 后在解压目录内执行旧版便携包的标题自检。验证了包内 DLL 加载、共享字体、回退日志和 600 帧标题画面。尚未在另一台电脑上验证。
