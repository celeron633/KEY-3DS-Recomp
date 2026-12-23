# 开发指南

本项目的运行时源码位于 [src/](../../src)。下表按职责列出[宿主编译清单](../../src/CMakeLists.txt)中的 C++ 文件，路径均相对 `src/`。各模块的调用顺序见[运行时架构](../architecture/README.md)。

## 按问题定位

| 问题 | 建议阅读顺序 |
| --- | --- |
| 启动失败、找不到 DLL | [启动与装载](#启动与装载) → 核对卡带指纹、模块路径和 ABI |
| 卡在转场、线程不再推进 | [内存与内核](#内存与内核) → 核对等待对象、唤醒事件和 [GSP 中断](#设备服务与音频) |
| 缺字、存档或服务报错 | [系统服务](#系统服务) → 按日志中的服务名和命令号定位处理函数 |
| 画面异常、上下屏错位 | [图形与显示](#图形与显示) → 区分绘制、显示传输和[窗口合成](#前端与平台) |
| 输入无响应、没有声音 | [前端与平台](#前端与平台) ↔ [设备服务与音频](#设备服务与音频) |
| 离线提示或本地通信异常 | [通信与离线处理](#通信与离线处理) → 区分账号状态、服务应答和传输 |

## 启动与装载

| 文件 | 简要用途 |
| --- | --- |
| [app/main.cpp](../../src/app/main.cpp) | 解析命令行，启动前端。在 `game_main` 中依次打开卡带、校验版本、装载模块并启动内核。 |
| [game/be4e.cpp](../../src/game/be4e.cpp) | 校验美版 Title ID、更新状态、程序长度和 SHA-256，拒绝与模块不匹配的输入。 |
| [loader/dump.cpp](../../src/loader/dump.cpp) | 解析卡带分区和 ExeFS，解压程序，建立 RomFS 文件索引并按偏移读取资源。 |
| [loader/loader.cpp](../../src/loader/loader.cpp) | 从 ExHeader 读取入口、栈大小和优先级，将程序映射到客体内存并清零 BSS。 |
| [cpu/game_code.cpp](../../src/cpu/game_code.cpp) | 加载游戏 DLL，查找模块导出符号，校验 ABI，保存函数表及其长度。 |
| [loader/mods.cpp](../../src/loader/mods.cpp) | 收集可选的资源替换和纹理目录。当前启动流程没有调用 `mods::apply`。 |
| [loader/level5.cpp](../../src/loader/level5.cpp) | 为可选资源覆盖解析 ARC0 归档，解压文件表并构造替换片段。 |

## 内存与内核

| 文件 | 简要用途 |
| --- | --- |
| [memory/memory.cpp](../../src/memory/memory.cpp) | 预留客体地址空间，提交和释放内存页，跟踪映射状态并转换宿主指针与客体地址。 |
| [cpu/dispatch.cpp](../../src/cpu/dispatch.cpp) | 查找函数入口，缺失时调用解释器，记录遗漏地址和异常。 |
| [cpu/interpreter/core.cpp](../../src/cpu/interpreter/core.cpp) | 控制回退执行和返回，处理条件、算术、移位和内存访问。指令解码分为 [ARM](../../src/cpu/interpreter/arm.cpp)、[Thumb](../../src/cpu/interpreter/thumb.cpp) 和 [VFP 与协处理器](../../src/cpu/interpreter/vfp.cpp)。 |
| [kernel/kernel.cpp](../../src/kernel/kernel.cpp) | 调度线程，管理句柄、等待对象和定时器。 |
| [kernel/svc.cpp](../../src/kernel/svc.cpp) | 按 SVC 编号分派内存、线程、同步和会话请求，将系统调用结果写回寄存器。 |
| [common/log.cpp](../../src/common/log.cpp) | 读取跟踪开关，保留近期日志和调用记录，输出致命错误并终止进程。 |

Windows 堆和线程栈的别名映射在 [platform/windows/alias.inc](../../src/platform/windows/alias.inc) 中，由内存实现直接包含。

## 系统服务

| 文件 | 简要用途 |
| --- | --- |
| [hle/service.cpp](../../src/hle/service.cpp) | 注册服务实例，从线程的 IPC 缓冲区读取请求，交给对应服务并记录未实现的命令。 |
| [hle/srv.cpp](../../src/hle/srv.cpp) | 实现 `srv:`，按服务名创建会话，返回句柄并处理通知订阅。 |
| [hle/apt.cpp](../../src/hle/apt.cpp) | 处理应用启动握手、唤醒参数、通知事件和系统查询，分派共享字体请求。 |
| [hle/shared_font.cpp](../../src/hle/shared_font.cpp) | 把字形、字宽和字符映射打包为 CFNU 字体块，返回共享内存地址和句柄。 |
| [hle/cfg.cpp](../../src/hle/cfg.cpp) | 提供美版区域、语言、系统配置块和设备信息。未知配置块记录日志并返回零。 |
| [hle/fs.cpp](../../src/hle/fs.cpp) | 实现归档、文件和目录会话，将 RomFS 读取交给卡带层，将存档和扩展数据写入本地目录。 |
| [hle/ptm.cpp](../../src/hle/ptm.cpp) | 应答电池、充电、开盖状态和计步器查询，使用固定的模拟状态。 |
| [hle/err.cpp](../../src/hle/err.cpp) | 解析游戏通过 `err:f` 主动上报的异常或结果码，输出相关寄存器和错误位置。 |
| [hle/stubs.cpp](../../src/hle/stubs.cpp) | 为应用管理、网络守护进程、后台任务等服务提供有限的命令应答。 |

## 设备服务与音频

| 文件 | 简要用途 |
| --- | --- |
| [hle/gsp.cpp](../../src/hle/gsp.cpp) | 消费 GX 命令队列，分派绘制、内存填充和显示传输，在 VBlank 时换帧并发送中断。 |
| [hle/hid.cpp](../../src/hle/hid.cpp) | 定时采集按键、摇杆和触摸状态，写入共享内存采样环并触发输入事件。 |
| [hle/y2r.cpp](../../src/hle/y2r.cpp) | 按游戏指定的系数、格式和缓冲区布局，把 YUV 视频帧转换为 RGB。 |
| [hle/dsp.cpp](../../src/hle/dsp.cpp) | 处理 DSP 组件、管道、信号量和中断注册，按音频帧周期调用 `audio::tick`。 |
| [audio/dsp_hle.cpp](../../src/audio/dsp_hle.cpp) | 从 DSP 共享内存读取音源参数，解码 PCM 和 ADPCM，混音后将立体声样本送往前端。 |

## 图形与显示

| 文件 | 简要用途 |
| --- | --- |
| [video/pica.cpp](../../src/video/pica.cpp) | 解析 PICA200 命令列表和寄存器写入，加载顶点、执行顶点程序并组装图元。 |
| [video/shader.cpp](../../src/video/shader.cpp) | 解释执行游戏运行时上传的 PICA200 顶点着色器指令。 |
| [video/gpu/gpu.cpp](../../src/video/gpu/gpu.cpp) | 通过 SDL_GPU 提交硬件绘制，管理渲染目标、管线、纹理缓存、读回和双屏输出纹理。 |
| [video/raster.cpp](../../src/video/raster.cpp) | 软件光栅路径，负责三角形裁剪、逐像素着色、纹理颜色组合、深度与模板测试和混合。 |
| [video/lighting.cpp](../../src/video/lighting.cpp) | 读取光源与查找表状态，计算片元的漫反射、高光和阴影。 |
| [video/texture.cpp](../../src/video/texture.cpp) | 从客体内存解码分块纹理和 ETC1 数据，实现纹理坐标寻址、过滤与采样。 |
| [video/transfer.cpp](../../src/video/transfer.cpp) | 处理显示传输、纹理复制、格式转换和缩小，读取 LCD 帧缓冲供前端显示。 |
| [video/widescreen.cpp](../../src/video/widescreen.cpp) | 管理上屏宽屏边距、内部倍率和增强渲染目标，协调清屏、显示传输与客体内存同步。 |
| [video/upscale.cpp](../../src/video/upscale.cpp) | 可选的纹理放大任务队列。后台调用外部工具并缓存结果，缺少工具时关闭该功能。 |

硬件后端使用的 GLSL 位于 [video/gpu/shaders/](../../src/video/gpu/shaders)。修改后安装 glslc，在 Windows x64 项目根目录运行 [python scripts/build-shaders.py](../../scripts/build-shaders.py) 更新嵌入的 SPIR-V 数据。这里的着色器与游戏上传的顶点程序分开维护。

## 前端与平台

| 文件 | 简要用途 |
| --- | --- |
| [frontend/sdl.cpp](../../src/frontend/sdl.cpp) | 创建窗口和游戏线程，处理键鼠、手柄、回放输入、双屏布局、截图及音频播放。 |
| [frontend/osd.cpp](../../src/frontend/osd.cpp) | 用 Dear ImGui 渲染游戏内菜单，处理导航、按键绑定、保存和放弃更改。 |
| [frontend/settings.cpp](../../src/frontend/settings.cpp) | 读写分组的 `settings.json`，管理显示、声音、语言、按键和手柄绑定的默认值。 |
| [platform/platform.cpp](../../src/platform/platform.cpp) | 定位配置和存档目录，管理多实例编号及持久化的模拟主机 ID。 |
| [platform/windows/font.cpp](../../src/platform/windows/font.cpp) | 通过 Windows GDI 将 Segoe UI 字符栅格化，输出字形透明度和字符前进宽度。 |
| [platform/windows/sha256.cpp](../../src/platform/windows/sha256.cpp) | 调用 Windows BCrypt 计算 SHA-256，供游戏版本校验使用。 |

## 通信与离线处理

| 文件 | 简要用途 |
| --- | --- |
| [hle/cecd.cpp](../../src/hle/cecd.cpp) | 处理 StreetPass 邮箱、状态和事件。首次读取不存在的本地邮箱时返回空结果。 |
| [hle/frd.cpp](../../src/hle/frd.cpp) | 处理好友服务的个人资料、好友列表、登录状态和游戏认证请求。 |
| [hle/offline.cpp](../../src/hle/offline.cpp) | 为网络连接、HTTP、相机、NFC 等服务返回离线或设备不可用状态。 |
| [hle/soc.cpp](../../src/hle/soc.cpp) | 将客体套接字请求转换为宿主调用。当前离线模式只允许初始化。 |
| [hle/uds.cpp](../../src/hle/uds.cpp) | 实现本地无线网络扫描、信标、节点加入与退出，以及游戏数据收发。 |
| [net/air.cpp](../../src/net/air.cpp) | 将本地无线帧封装为 UDP 消息，连接本机或指定的中继并收发数据。 |
| [net/relay.cpp](../../src/net/relay.cpp) | 管理中继房间、成员超时、房间查询和帧转发。 |
| [net/offline.cpp](../../src/net/offline.cpp) | 提供离线账号接口，关闭在线登录并返回空账号和认证结果。 |

以上描述的是代码职责。在线账号、本地无线和可选图形功能的实现范围不同，第一关回放没有验收全部功能。

## 修改与验证

- 新增宿主 `.cpp` 时更新 [src/CMakeLists.txt](../../src/CMakeLists.txt)。只改宿主可单独构建 `KEY-3DS.exe`。
- [module/module.c](../../module/module.c) 提供 DLL 入口，[src/cpu/arm_ops.c](../../src/cpu/arm_ops.c) 提供两端共用的 ARM 运算。修改这些文件或[公共 ABI](../../include/recomp_module.h)时，按[构建说明](../build/README.md)重建受影响的目标。
- 生成代码放在 `build/game/`，回放和菜单测试输出放在 `build/run/`。试玩设置与存档位于 EXE 旁的 `data/`，截图和音频日志位于 `captures/`。`local/` 只放分析数据和参考仓库。改动启动流程后做标题自检，改动调度、输入或渲染后再做[第一关回放](../testing/README.md)。
