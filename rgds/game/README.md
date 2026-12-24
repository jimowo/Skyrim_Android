# RG DS 经典版构建记录

[性能复盘与复测清单](PERFORMANCE.md) 汇总日常设置、独立实验、踩坑记录和退出检查。

目标为 Steam App 72850 的 PC 经典版。已检查英文版 Build 15039560，TESV.exe 的 Windows 文件版本为 1.9.32.0，SHA-1 为 F39AECEBF6E332616C4C518617073F6E8250E0F8，符合上游 1.9.32.0.8 的哈希前缀。原始 Steam 文件含 .bind 节，运行时拒绝直接加载。完整构建还需要本机已有的 TESV_unpacked.exe。构建和部署检查不验证主菜单。

## 增量部署

针对 本地日志 `classic-start.log` 缺少的两个文件，在仓库根目录用 PowerShell 7 执行。先按下文准备同级 SDK。掌机应已安装经典版资源和 Peel3DS，且 SSH 主机密钥已核实。默认私钥为 `~/.ssh/rgds`，可用 `-Key` 指定。

示例中的 "rgds.local" 请替换为掌机实际主机名或 IP。

```powershell
$game='D:\SteamLibrary\steamapps\common\Skyrim'
$device='root@rgds.local'
./rgds/game/package.ps1 -GameDir $game -Device $device -Preflight
./rgds/game/package.ps1 -GameDir $game -Jobs 4 -Device $device
```

省略 `-Device` 可离线构建。脚本检查输入、SDK 和 Python，再执行生成、链接、剥离符号及 AArch64 ELF 检查。私用目录 `../rgds-sdk/private/classic-kit/ports` 包含 Skyrim.sh 和 skyrim/bin 下的 lb、libdxvk_d3d9.so、display_test。lb 含本地转换结果，仅供自用。不要分发该目录、生成源码、游戏文件或 DLL。

指定设备后，预检还会检查 /data/roms/ports 下已有安装、架构、驱动脚本、GPU 占用、TESV.exe 和三个 DLL 的 SHA-256，以及四个核心资源的长度。正式部署只补缺失文件，TESV_unpacked.exe 从本机游戏目录直传到掌机 skyrim/gamedata，不进入套件。已有同哈希文件会跳过，遇到不同版本会停止，请先自行备份并移开冲突文件。没有自动覆盖、同步 Data、切换 GPU 或启动游戏的步骤。离线安装时需自行将该 EXE 放入相同位置。

## 掌机依赖测试

只构建独立依赖测试时，使用以下命令。测试程序不包含 TESV 入口，不会进入游戏。

```powershell
$game='D:\SteamLibrary\steamapps\common\Skyrim'
./rgds/game/generate.ps1 -GameDir $game -LibrariesOnly
./rgds/game/build.ps1 -Jobs 4
```

从掌机的 /data/roms/ports/skyrim 目录运行 sh video-test.sh。脚本使用 bin/bink_test、bin/libdxvk_d3d9.so 和 gamedata 中的文件，不切换驱动。D3DXVec3Normalize 应返回 (0.6, 0.8, 0)，X3DAudioInitialize 应返回声道掩码 3。解码启动视频前 90 帧，验证第 1、30、90 帧的尺寸与内容变化。测试帧在退出时清理。详见 [测试日志](../logs/classic-libraries.log)。Bink 生成时 502 个候选函数转换成功，1 个候选被拒绝。这些测试仅覆盖调用过的函数。

## 构建

沿用 [交叉编译环境](../cross/README.md) 和 [显示依赖](../cube/README.md)。在 Windows PowerShell 7 仓库根目录执行。生成工具使用 SDK 的 tools 目录内 capstone 5.0.9、pefile 2024.8.26，并按上游 tools/regen_gen.sh 的地址和模块名生成。默认 Python 使用本机 Codex Python，可用 -Python 指定其他解释器。

```powershell
./rgds/game/generate.ps1 -DirectXOnly
./rgds/game/build.ps1 -Jobs 4
```

生成输入优先使用用户指定目录，两个 32 位 DirectX 库也可取自 Windows SysWOW64。生成结果和分析记录仅在同级 rgds-sdk/private 下保存。首次实测 X3DAudio1_7 转换 79 个候选函数、拒绝 7 个，d3dx9_42 转换 5682 个、拒绝 231 个。部分候选可能是误识别，能否覆盖游戏调用需实测。不要随包分发生成结果、依赖 DLL 或游戏文件。

拥有匹配版本的游戏以及项目所需、可合法使用的 TESV_unpacked.exe 后，可按以下流程进行完整构建。检查脚本验证核心文件、PE 架构、原始版本标识和各模块生成时的输入哈希，不检查每个资源包的完整性。检查会拒绝仍带 .bind 节的输入，并检查默认数量的 C 分片。请保持 LIFT_FILES 未设置。

```powershell
$game='D:\SteamLibrary\steamapps\common\Skyrim'
./rgds/game/check.ps1 -GameDir $game -InputsOnly
./rgds/game/generate.ps1 -GameDir $game
./rgds/game/build.ps1 -GameDir $game -Jobs 2
```

## 掌机布局

- ports/Skyrim.sh 为入口。ports/skyrim/bin/ 放 rgds-sdk/game-bin 的 lb 和 libdxvk_d3d9.so。display_test 仅供 --test 使用。
- ports/skyrim/gamedata/ 放匹配的 TESV.exe、TESV_unpacked.exe、binkw32.dll、d3dx9_42.dll、X3DAudio1_7.dll、low.ini 和完整 Data/，包括英语语音和文本。确保与生成时版本一致。首次不启用 DLC、高清材质和模组。
- save、cache、logs 与游戏数据分离。默认启动在检查输入完整后才使用 Peel3DS 驱动。sh Skyrim.sh --test 仅做离屏测试，仍会临时切换 GPU，测试后检查 logs/start.log 末尾的 RESTORED。

## 显示

RGDS_DMABUF 构建使用隐藏的 SDL dummy 窗口，保留 SDL 声音和手柄初始化。D3D9 桥强制单后缓冲、关闭 MSAA。DXVK Present 绑定单个交换链，双 DRM 缓冲交替显示。640×480 BGRA8 直接复制，其他受支持的尺寸或格式用 Vulkan blit 等比缩放，空白处填黑。按设备格式能力选择线性或最近邻。交换链销毁时释放后端对象。画面校验回调只由 display_test 注册，游戏不校验颜色、变化或帧数。

离屏测试执行 640×480 → 480×360 → 640×360 → 640×480 的三次 D3D9 Reset，验证画面变化和恢复驱动。离屏测试没有 KMS 翻页，不能用来估算游戏速度。暂未支持多交换链或部分呈现区域。


## SSH 主菜单验证

BananaOS 菜单持有 DRM master 时，SSH 直接运行默认入口会报 drmSetMaster busy。上屏可从 Ports 菜单启动，也可用下面的 BananaOS 启动接口。通过 SSH 执行以下命令可运行完整游戏并离屏采样，仍会临时切换 GPU。

```sh
cd /data/roms/ports
RGDS_CAPTURE=1 sh Skyrim.sh --offscreen
```

从另一个 SSH 会话查看 skyrim/logs/start.log。Capture 行给出临时文件路径，每 30 帧更新一次 640×480 BGRA 原始画面，退出时自动清理。无需采样时省略 RGDS_CAPTURE。确认 /run/peel-gpu 中的进程是本次启动脚本后，向该脚本发送 TERM，检查 RESTORED、panfrost、renderD128、原调频策略和占用标记。不要直接杀掉驱动监控进程。

RG DS 的 Mali-G52 g29p1 未提供 shaderClipDistance，构建时不声明用户裁剪平面。该驱动在编译包含可选 Fetch4 分支的游戏着色器时还会崩溃，因此 RGDS_DMABUF 采用常规纹理采样，未启用 Fetch4。主菜单测试不能覆盖依赖这些功能的游戏场景。

## SSH 上屏与手柄

在 BananaOS 主菜单空闲、没有运行其他游戏时，从 SSH 使用系统启动接口。该接口让菜单主动释放 DRM master，保留原有 Ports 退出和恢复流程。

```sh
cd /data/roms/ports
test -s Skyrim.sh && test ! -e /run/peel-gpu && test ! -e /run/banana/launch &&
    echo /data/roms/ports/Skyrim.sh > /run/banana/launch
tail -f skyrim/logs/start.log
```

确认 DRM master=1、offscreen=0 和 DSI-2 连接器。DSI-2 每约 5 秒报告实际翻页帧率、区间内最长帧间隔、累计翻页数和 CRTC 校验次数。若需留取画面，在入口脚本运行 lb 前设置 RGDS_CAPTURE=1。采样默认关闭。SDL 使用隐藏窗口，入口已允许后台手柄事件。实测内置 retrogame_joypad 使用方向键选项，A 确认，右摇杆转动视角。

从 Ports 启动时，Peel 恢复的是启动器运行期间的调频策略，可能为 performance。回到 BananaOS 后再核对系统空闲策略及双屏 enabled 状态。游戏日志中的 RESTORED 只反映前一步。

### 新游戏上屏记录

两轮均从 BananaOS 启动，使用内置手柄 evdev 节点注入按键。第一轮 203 秒，第二轮 211 秒，均进入海尔根马车并通过 TERM 请求退出。确认方向键、A、右摇杆、Start 和 B 的画面响应。未测试实体按键触点或长时间游玩。

| 渲染方式 | 开场采样翻页区间 | 秒 | 平均 FPS |
| --- | --- | ---: | ---: |
| 640×480，默认分析采样 | 2833–3277 | 86.73 | 5.12 |
| 480×360，关闭分析采样，放大至 640×480 | 2670–3186 | 86.71 | 5.95 |

区间从切场长停顿后开始，含片名和马车，不含暂停菜单。两轮均启用画面采样，视角和分析设置不同，无法单独归因于分辨率。第二轮使用独立存档目录、noprof.txt 和 LB_WINDOW=480x360。已存在的 SkyrimPrefs.ini 优先于首次初始化的窗口尺寸。保留原生分辨率作为默认设置。日志仍提示 0x0161 音频源静音。

## 上屏性能诊断

默认上屏使用异步翻页。DXVK 提交线程先将命令交给 Vulkan 队列，随后在同一图形队列上提交带图像屏障的复制命令。独立线程等待复制完成的 Vulkan fence，再完成 DRM 翻页。下一次 Present 和销毁后缓冲之前会等待上一帧完成，避免重复使用仍在扫描的缓冲或重置仍在使用的命令池。最多一个待显示帧。离屏和像素校验仍使用同步路径。

- 在启动入口中设置 `export RGDS_SYNC=1` 可恢复原来的同步等待，便于回归对比。恢复异步时取消设置。
- `export RGDS_TIMING=1` 开启 Present 分段统计。host 表示上次 Present 返回到本次开始的墙钟时间，含游戏逻辑、绘制调用和中间阻塞。cs 是 Flush 和同步命令流线程。wait 在同步模式是设备空闲等待，在异步模式是前一帧尚未完成的等待。scan 包含借用图形队列和提交复制，同步模式还含等待复制及翻页。异步模式的后台耗时与下一帧重叠。以上不是 GPU 硬件计时。
- draws、passes、submits 是 DXVK 的每帧平均绘制、渲染通道和队列提交次数。以 DSI-2 翻页增量除以各窗口总时长计算实际 FPS。Present 和 DSI-2 独立分窗，短窗口可能错开一帧或跨过不同场景。
- `save/noprof.txt` 可关闭每毫秒 SIGPROF 采样及周期性符号解析，保留看门狗和 CPU 线程统计。删除该空标记可恢复采样。基准测试使用独立 save-perf 目录、该标记、640×480 低画质、上屏抓帧及分段计时。

### 640×480 马车同步与异步对照

同一掌机、同一份低画质配置，Mali-G52 g29p1，GPU 采样频率 800 MHz。两轮均通过 BananaOS 前台启动，确认 NEW 后不操作视角。排除切换进入三维场景的长停顿及其后第一个着色器编译窗口，再统计连续 17 个约 5 秒的翻页窗口。实际帧率取总翻页数除以总时长。分段计时按 Present 帧数加权。

| 指标 | 原同步路径 | 单帧异步 |
| --- | ---: | ---: |
| 翻页起止 | 2406–2880 | 2201–2846 |
| 翻页数 / 秒数 | 474 / 86.49 | 645 / 86.53 |
| 平均 FPS | 5.48 | 7.45 |
| 分窗 FPS 范围 | 4.39–7.43 | 6.04–9.87 |
| 最长帧间隔（ms） | 633 | 633 |
| host（ms/帧） | 102.1 | 103.7 |
| cs（ms/帧） | 3.0 | 5.1 |
| wait（ms/帧） | 67.9 | 25.0 |
| scan（ms/帧） | 9.5 | 0.3 |
| 绘制 / 通道 / 提交（每帧） | 1598 / 78 / 8.7 | 1536 / 76 / 8.6 |

异步路径减少了主线程暴露的等待，CPU 与 GPU 工作可重叠。马车路段看门狗报告的进程 CPU 占用样本从约 1.66 核升至 2.31 核，主线程从约 0.43 核升至 0.67 核。两个工作线程经常停在 WaitForSingleObject，但看门狗的 calls 统计全部导入调用，不能据此推算轮询频率。未测得 GPU 硬件忙碌率。两轮各一次，实际绘制量略有差异，无法按完全相同的游戏帧逐一对齐。切场仍有约 3.4 秒停顿，马车表现不能代表其他区域。

### 640×480 最低画质测试

启动一次生成配置后，退出游戏，在设备上执行 `cd /data/roms/ports/skyrim && python3 minimum.py save`。打包会带上脚本，部署时不会自动重写已有配置。脚本先解析两份 INI，再按节写入，首次修改保留同目录的 `.before-minimum` 备份。重写会丢弃 INI 注释。恢复时退出游戏，在 `save/Documents/My Games/Skyrim` 中分别把这两份备份复制回原文件名。测试可改用单独的 save 副本。

关闭或压低草地、阴影、反射、抗锯齿、贴花、纹理和远景。保留必要的近景距离，过度降低包围半径和距离倍数会令车厢消失。部分开关可能被引擎忽略。启动器默认报告两个来宾 CPU，可用 RGDS_GAME_CPUS=4 恢复，主机不绑核。仅在经典版两处锁重试点连续让出 CPU 后间歇短睡。COM 对象查找使用原子发布的指针缓存，写入仍受锁保护。启用 RGDS_IMPORTS=1 可采样导入调用，正式计时关闭。

马车复测（设备日志 logs/minimum3.log）取切场后 17 个连续窗口，DSI-2 翻页 3884–4750，866 帧 / 86.06 秒，平均 10.06 FPS，分窗 5.94–12.96，最长间隔 1566.7 ms。此前切场另有 3216.6 ms 停顿。Present 相邻窗口按帧加权，host / cs / wait / scan 约 88.6 / 3.6 / 6.5 / 0.6 ms，每帧约 970 次绘制、63 个通道和 6.2 次提交。此轮同时改了配置和代码，无法分离各自贡献。

BananaOS 0.8.1 的 Bilinana 附带 libavfilter.so.9。独立测试用 testsrc2=size=640x480:rate=10:duration=2.4，分别接 framerate=fps=30 或 minterpolate=fps=30:me=epzs:mb_size=16:search_param=8，再接 buffersink 读到 EOF。空闲设备单次吞吐分别为 549 和 5.45 帧/秒，不含游戏、BGRA 转换、同步及显示。当前 scanout.c 从 Vulkan 图像复制到 DRM 缓冲区后直接翻页，没有供通用插帧层拦截的 vkQueuePresentKHR。游戏未启用插帧。

### 实验性插帧和超分适配边界

启动器默认关闭插帧。实验时在独立启动器副本的游戏进程启动前加入 `export RGDS_FG=4 RGDS_TIMING=1`，通过 BananaOS 菜单启动。需要异步上屏。退出后删去该行即可恢复。保留原生 640×480。显示线程在 Vulkan fence 完成后读取两帧，按 16×16 区域稀疏匹配运动，ARM NEON 合成 1/4、1/2、3/4 时刻的画面，使用两个额外 DRM 缓冲区交替翻页。根据排除呈现等待的渲染时间跳过快速帧和停顿，按亮度变化过滤静止画面和部分切场。无深度和遮挡信息，可能出现块边界、错位、重影和额外输入延迟。生成帧紧接着翻页，间隔并不均匀。

DSI-2 行的 fps 和最长间隔按原生帧统计，flips 含生成帧。FG 行的 native 和 total 分别统计窗口内原生帧和实际完成的翻页，generated 为累计插帧数。对单次启动日志运行 `python3 measure_fg.py LOG START_FLIP`，START_FLIP 取三维切场窗口末尾累计翻页数，默认核对后续 17 个窗口。不能把 output 当作游戏引擎帧率。

AMD FidelityFX-SDK 7539ae8（2.4.0）的 Kits/FidelityFX/upscalers/fsr3/include/ffx_fsr3upscaler.h 定义 3.1.6。Mali-G52 实测 Vulkan 1.3.303、FP16、子组宽度固定 8。当前 rgds_frame 只接收最终颜色图像。FSR 3.1.6 需要在 HUD 绘制之前取得深度、运动矢量、带抖动的颜色和对应抖动偏移等，另行适配 Vulkan 计算管线并验证性能。以上插帧没有使用 AMD FSR。

设备日志 logs/fg2.log，起点 1901，17 窗共 86.19 秒，原生 740 帧（8.59 FPS），生成 1824 帧，实际翻页 2564 次（29.75 FPS）。10 个窗口达到 30 FPS，最长原生间隔 1533 ms。后 13 窗平均输出 33.76 FPS。无插帧时原生 10.06 FPS，默认保留无插帧。抓图来自原生帧，不能用于评价生成帧质量。

### Cortex-A55 原生渲染测试

构建时在 SDK 的 game/tuned 下产生私有中间文件。游戏内存由 main.c 在启动时一次性映射，生成函数在入口保存该基址，保留原先的共享访问和原子语义。编译器按 Cortex-A55 选择指令。64 个 exe 块的 .text 合计由 80,584,564 字节降至 74,435,040 字节。导入分发对已登记的线程保留看门狗记录，将诊断、首次调用和错误处理移出常用路径。

可在启动器中设置 RGDS_PROFILE=main 仅采集主线程 CPU 时间，这会覆盖 save/noprof.txt。RGDS_BACKTRACE=1 开启原有的第 130 秒线程回溯。正式测速关闭这两项。tune-profile.log 中主线程两次场景采样的 memcpy 占比为 12.4% 和 16.1%，混合了不同调用位置，不能据此把所有开销归给显卡上传。采样和解析符号本身也影响运行时间。

### 经典版 Mod 试验前检查

本次设备 gamedata/DATA 仅有 Skyrim.esm 与 Update.esm。只选经典版资源，核对插件的全部 master，避免直接覆盖 BSA 或安装需要 SKSE 的系统插件。当前版本在日志中查找的激活文件为 save/Documents/Skyrim/Plugins.txt，与画质 INI 所在的目录不同。测试启动器使用哪个 save 副本，就应核对该副本的激活文件。加载成功需用实际文件访问与游戏画面验证。

可优先评估 [PerformanceHitRelief_RE](https://www.nexusmods.com/skyrim/mods/78464?tab=description) 的静态植被、雾和粒子选项。作者说明兼容 1.9.32，无需 DLC，树木功能在更新记录与描述中不一致。需要按安装器选项解包。单独对照 [Skyrim Performance PLUS](https://www.nexusmods.com/skyrim/mods/6387?tab=files) 的松针和天气纹理，避免多包覆盖同一资源。未随移植包提供或安装第三方 Mod。

无 Mod、无插帧、无采样的 640×480 验证见设备 logs/tune-native.log。翻页 2015–2905，17 窗合计 890 帧 / 85.91 秒，10.36 FPS，分窗 7.57–13.36 FPS。最长间隔 1366.7 ms。相邻 Present 窗口 host / cs / wait / scan 约 82.1 / 3.5 / 10.4 / 0.5 ms，每帧 965 次绘制。前一构建 10.06 FPS，差异小，单轮不足以证明独立优化的收益。

### 缓冲区上传与主线程采样

RGDS_UPLOADS=1 每 60 次主线程 Present 输出一次桥接层解锁回写量、耗时和首次缓冲区读回。RGDS_PROFILE=main 同时按 AArch64 链接寄存器记录 memcpy 样本的常见返回点。仅凭叶函数返回地址不能重建完整栈。设备 logs/upload2.log 两个马车阶段样本中 DXVK FlushBuffer 分别为 588、920 次，远高于桥接层 shadow_end 的 40、32 次。该轮有采样开销，不作正常帧率基准。

RG DS 后端进入临时缓冲区上传模式后，用普通 CPU 内存保存锁定内容，避免每次 FlushBuffer 都从 Vulkan 映射读回。仅处理单个不超过 16 MiB 的缓冲区，分配失败回退。ProcessVertices 写入前会同步并停用该对象的缓存。RGDS_UNCACHED_UPLOAD=1 可关闭这项优化。开启缓存后仍可能受 GPU 和翻页等待限制。常量设置在非录制、无浮点模拟且尚未标脏时，逐字节核对一致的浮点常量，避免重复分配常量缓冲区切片。

同一设备的无 Mod 对照见 logs/cached-fg.log。640×480、RGDS_FG=4，翻页 1958–4723 的 17 个窗口共 87.65 秒，761 个原生帧加 2004 个生成帧，原生 8.68 FPS，上屏 31.55 FPS。14 个窗口达到 30 FPS，最低 8.57 FPS，最长原生帧间隔 1633 ms。后 13 窗上屏均值 34.71 FPS。上屏统计无法反映输入响应和插帧伪影。关闭插帧的缓存上传测试为 10.38 FPS，与先前 10.36 FPS 接近。

### 经典版 Mod 组合实测

设备 logs/combo1.log 使用独立 save-modtest1 与 /tmp 下的临时游戏目录，原版文件逐个链接。PHR_RE 1.4 选择 meshes 和 All-In-One，Plugins.txt 按 Skyrim.esm、Update.esm、PHR_RE.esp 排列。[Archive] 设置 bInvalidateOlderFiles=1 和空的 sResourceDataDirsFinal。[Terrible Textures for Weak Computers](https://www.nexusmods.com/skyrim/mods/22777?tab=files) 使用 Main File，排除 textures/terrain/tamriel/trees/tamrieltreelod.dds。确认 ESP 打开成功，场景开始时已有 393 个 DDS 和 v2remove.nif 被读取。

同构建、同分辨率、RGDS_FG=4，从 flips=1601 后统计 17 窗。86.34 秒内原生 809 帧，生成 2010 帧，上屏 2819 帧。原生 9.37 FPS，上屏 32.65 FPS，13 窗至少 30 FPS，范围 11.68–44.11 FPS，最长原生间隔 1766.6 ms。后 13 窗上屏均值 36.72 FPS，最低 31.66 FPS。临时目录使用 tmpfs，单轮差异包含文件系统与加载波动。截图只采原生帧。退出后恢复正常启动器和 Panfrost，常规启动不加载这两个 Mod。

### 缩短视距和等待统计

对独立配置副本执行 python3 minimum.py /data/roms/ports/skyrim/save-modnear --near 即可使用短视距。它保留 640×480 和角色距离，将物件和物品距离倍率改为 0.3 与 0.2，树木加载距离 1024，地形最大距离 4096。省略 --near 可回到常规最低预设。两种预设均保留首次修改前的备份。Mod 文件和插件激活需另行准备。

关闭插帧、保留上述两个 Mod。logs/combo-native.log 从翻页 1551 到 2535，86.07 秒，11.43 FPS，约 783 次绘制/帧。logs/near-wait.log 从 1649 到 2726，85.69 秒，11.94 FPS，约 695 次绘制/帧，分窗 8.77–15.30 FPS，最长间隔 1666.7 ms。后 13 窗 12.14 FPS，最长间隔 298.1 ms。短视距这轮同时启用等待统计，单轮差异不能完全归因于视距。

仅在诊断时设置 RGDS_WAIT_STATS=1，关闭时移除变量。每次看门狗报告按线程槽清零。single 是单对象等待，poll 是其中零超时查询，job 是其中来自 0xA59095 的等待。parks 包含单对象和多对象等待进入条件变量的次数。retry 和 backoff 分别统计两处锁循环中的 Sleep(0) 和触发短睡眠的次数。第 90–120 秒，两工作线程各有 1455 次零超时查询，主线程为零。主线程仍有 1092 次任务等待调用，次数不能直接换算为阻塞耗时。

### CPU、GPU 和共享内存对照

同一 lb（46d54457 开头），640×480、短视距、两个 Mod、关闭插帧，开启 RGDS_TIMING 和 RGDS_WAIT_STATS。每轮从首次超过 1500 次绘制的窗口结束起测后续 17 窗，后 13 窗用于减少开场干扰。频率为设备实测，临时限频仅用于对照。

|设备日志|CPU MHz|GPU MHz|翻页|整段 FPS|后 13 窗 FPS|后段 draws/帧|后段 DDR 读+写 GB/s|
|---|---:|---:|---|---:|---:|---:|---:|
|diag-full.log|1992|800|1513–2549|12.06|12.26|640|未同步采集|
|diag-gpu.log|1992|600|1544–2519|11.34|11.58|640|2.08+0.62|
|diag-cpu.log|1416|800|1825–2739|10.62|11.03|646|2.01+0.60|
|diag-full2.log|1992|800|1553–2560|11.66|11.91|644|2.16+0.64|

相对两轮满频均值，CPU 降频 28.9% 时整段下降 10.4%，GPU 降频 25% 时下降 4.4%。后段呈现等待分别约 6.6、21.1 ms，满频约 13.8 ms。单次降频有场景波动，不能据此推算绝对利用率。CPU 侧影响较大，GPU 也参与限制。主线程 WaitStats 的 job_ms 仅计 0xA59095，other_ms 计其他单对象等待，按返回时归窗。满频复测第 90–120 秒分别为 436 和 3102 ms。

在设备上运行 python3 measure_ddr.py --samples 17，每 5 秒读取系统 DDR 和 lb 主线程 PMU，不修改频率。DDR 为十进制 MB/s，含显示等其他流量，不能归给单个进程。设备 logs/pmu-{gpu,cpu,full}.txt 是实验时按翻页分窗的原始数据，前三列为窗口序号、起始翻页和当前翻页，后面是读、写、DDR 周期、主线程周期、指令和 L2D 重填的每秒速率（百万单位）。满频后段约 0.31 指令/周期。额外三个 7 秒样本的 stall_backend/cpu_cycles 约 53%，ll_cache_miss_rd 每秒约 250–270 万。后端停顿也包括执行依赖。单线程 16 MiB 循环拷贝读写合计约 5.25 GB/s，仅作参照。实测可用内存超过 1.2 GiB，无交换，内存 PSI 接近零；CMA 空闲一度低于 1 MiB，未观察到分配失败。不能排除短时带宽竞争或访存延迟。

### Mali 托管缓冲区上传

启动器默认设置 RGDS_RENAME_UPLOAD=1 和 RGDS_EARLY_CACHE=1。用 RGDS_FAST_UPLOAD=0 启动可同时关闭。对不超过 256 KiB 的托管顶点和索引缓冲区，再次完整写入时提前启用 CPU 缓存。完整脏区上传到新的主机可写绘制切片，命令线程切换绑定并按原生命周期回收旧切片。局部更新继续通过传输命令，GPU 写入、嵌套锁定和缺失缓存时不走切片替换。

640×480，无插帧，同一台设备，17 窗。两个 Mod 和短视距下，两轮满频对照均值 11.86 FPS；仅切换切片的 diag-rename.log 为 12.64 FPS；同时提前缓存的 diag-early.log 翻页 1642–2884，86.77 秒，14.31 FPS，分窗 11.41–16.54，最长间隔 1686.9 ms。后 13 窗每帧渲染通道约 62.5 → 41.4 → 18.3，DDR 读写总量约 2.80 → 2.71 → 2.48 GB/s。仅用原版资源和常规最低预设的 diag-early-original.log 翻页 1595–2702，87.59 秒，12.64 FPS，最长间隔 1849.8 ms。三轮均主动退出。测试各使用独立配置，更新正常启动器不会修改正式存档或加载测试 Mod。

### 主线程等待和调度实验

RGDS_WAIT_STATS=1 时，MainWait 对主线程耗时至少 2 ms 的单对象等待每 16 次取一次样本。wake_slot 是本次等待期间最后一次发出条件变量通知的来宾线程槽，-1 表示没有捕获，不能据此推算通知者的 CPU 耗时。diag-jobs3.log 中 82 条样本有 78 条在 0x006F3F53 等待工作线程完成。项目生成代码显示此处遍历工作线程数组，对每个有效项等待完成事件。没有跳过任何同步。

640×480、短视距、两个 Mod、快速上传、无插帧，17 个窗口。diag-jobs3.log 报告 3 个来宾 CPU，14.25 FPS。diag-pin3.log 将主线程和两个工作线程分别绑定到核 3、2、1，14.36 FPS。diag-threadprofile.log 使用默认的两个来宾 CPU 和系统调度，14.27 FPS。diag-dispatch2.log 增加冲突缓存并改变导入分发后为 14.26 FPS，已撤回。后两轮各在马车路段取 24 秒线程 CPU 样本，两个工作线程 rt_call 合计占比约 3.25% 和 2.88%。采样会引入额外开销。保留默认调度和原分发。

### 可选 x87 浮点栈优化

在 build.ps1 或 package.ps1 参数末尾加 `-ScalarFP` 启用，要求 Python 3.9 或更高版本。常规构建默认关闭。切换选项会重新编译 64 个分片。只改写 SDK 的 game/tuned 私有副本，保留 private/gen 生成源文件。运行 `python -B rgds/game/test_fp_stack.py` 检查栈边界、读写顺序和不支持的语句。

fp_stack.py 只处理可独立求值、入栈出栈平衡的直线代码。每个临时槽使用 double，按原顺序访问来宾内存，在区段末尾写回被覆盖的 x87 物理槽。访问区段外的浮点栈值、未知语句、跳转和调用会中止匹配。没有启用 fast-math。设备版本匹配到 4009 个区段。矩阵函数 0x447ED0 的 10 万次随机对照含未对齐和重叠地址，CPU 及测试内存一致。另取 128 段做 65536 组常规输入对照均一致，但随机位模式的 65536 组中有 5 组 NaN 的符号或载荷位不同，因此本实验不保证按位一致。

设备 logs/diag-fp-stack.log，lb 哈希前缀 d90f5138，双来宾 CPU、两个 Mod、短视距、640×480、关闭插帧。翻页 1627–2884，1257 帧 / 86.88 秒 = 14.47 FPS，17 窗范围 12.03–16.29 FPS，最长间隔 1553.3 ms。后 13 窗均值 14.41 FPS、最长间隔 283.3 ms。24 秒采样中，0x447ED0 占两工作线程的比例从 503/30803 降至 224/30198，主线程从 455/15341 降至 281/14731。整段仅比先前 14.31 FPS 高约 1.1%，尚不足以排除单轮波动。设备日常使用 2e08b91e 开头的默认版本。

### 小块复制跳转实验（已撤回）

0xF52E30 的大块正向复制已有 rt_movsd 和宿主 memmove。试验仅对短块及余数字节的跳转表增加直接分支，保留来宾表读取与未命中回退。掌机上对 0–1024 字节、4 种源对齐、4 种目标对齐、4 组相对位置执行 65600 次新旧对照，寄存器和测试内存一致。24 秒主线程采样占比从 597/15341 降至 471/15163。设备 logs/diag-copyjump.log 使用短视距、双来宾 CPU、两个 Mod、640×480、无插帧。翻页 1721–2962 共 1241 帧 / 87.16 秒，整段 14.24 FPS，分窗 11.27–16.15 FPS，最长间隔 1683.4 ms。后 13 窗为 14.18 FPS。与 diag-threadprofile.log 的 14.27 FPS 相近，未保留此项改动。重新打包校验了 2e08b91e 版本。

### 马车场景的内存压力复测

640×480、双 Mod、短视距、关闭插帧，使用 2e08b91e 版本和独立测试配置。diag-grid3.log 将 uGridsToLoad 设为 3、户外缓存设为 16，1218 帧 / 85.88 秒，14.18 FPS。diag-bonelod.log 保持原网格，Animation 中设置 fBoneLODDistanceScale=4、fAnimInterpNearDist=100、fAnimInterpFarDist=250，1244 帧 / 86.54 秒，14.37 FPS，最长翻页间隔 1483.2 ms，后 13 窗最长 297.6 ms。未独立验证引擎是否采用每个 INI 值。相对 14.31 FPS 未见明确收益，两项均未纳入默认配置。

后 13 窗 DDR 读写分别约 2.47、2.50 GB/s。第二轮启动后至马车后段 pgscan_direct、allocstall_normal、pgmajfault 保持 59155、986、579。退出前可用 1487836 KiB，CmaFree 仅 240 KiB，内存压力 avg10 为零。可用 python3 measure_ddr.py --ddr-only --interval 0.05 --samples 140 复测系统短窗口读写。一次同频率采样的读写合计中位约 2.79、峰值 3.35 GB/s。窗口均值无法排除更短的竞争或缓存未命中延迟。

### 极短视距（可选）

在掌机 skyrim 目录运行 python3 minimum.py save-test --tight，参数 save-test 替换为已经初始化的独立测试配置目录。相比 --near，人物、物件、道具淡出倍率依次改为 1.2、0.2、0.1。远处物体和人物可能突然出现。原有 --near 和默认设置不变。设备临时副本上对照确认 --tight 生成的两个 INI 与实测配置逐字节一致。

diag-tight1.log，双 Mod、640×480、双来宾 CPU、快速上传、无插帧。翻页 1576–2851，1275 帧 / 85.75 秒 = 14.87 FPS，17 窗 9.14–17.48 FPS，最长间隔 2066.6 ms。后 13 窗 14.87 FPS、最长间隔 316.8 ms，平均 538 draws/帧、DDR 读写 2.27 GB/s。后段一次 7.03 秒 schedstat 差分中主线程运行 4.33 秒、排队 0.26 秒，余下时间包含同步等待。末个 WaitStats 窗口 other_ms 达 9237，主线程长等待仍采到 0x006F3F53。短时检查马车行进与近处乘客显示正常，未验证完整任务。

### 动画并行与透明大页对照

双 Mod、--tight、640×480、无插帧。每项从新游戏第一次高绘制窗口结束起统计 17 窗。仅改独立测试配置。两个大页开关仅适用于 RGDS Skyrim 构建，均默认关闭。设置为 1 时只调用 madvise(MADV_HUGEPAGE)，不更改系统策略。检查进程 smaps_rollup 的 AnonHugePages 确认实际覆盖量。

|设备日志|改动|整段 FPS|后 13 窗 FPS|整段最长间隔 ms|
|---|---|---:|---:|---:|
|diag-tight1.log|对照|14.87|14.87|2066.6|
|diag-paranim.log|General 下 bParallelAnimUpdate 和 bUseThreadedMorpher 设为 1，未确认引擎读取|14.69|14.77|1702.6|
|diag-heapthp.log|RGDS_HEAP_THP=1，来宾堆，观察到 58 MiB 大页|14.57|14.72|1750.0|
|diag-vathp.log|RGDS_VA_THP=1，VirtualAlloc 前 512 MiB，观察到 220 MiB 大页|14.93|15.00|1699.9|

最后一轮 1300 帧 / 87.05 秒，后段最长间隔 318.4 ms。不同轮次绘制量有差异，无法确定 0.4% 的提升可重复。通过 thread slot taken 的来宾 ID 关联看门狗 guest 字段取得 Linux TID，不能直接把 wake_slot 当作看门狗线程序号。最后一轮两工作线程 TID 1654 和 1655 的 6 秒 PMU 样本合计约 47.64 亿条指令，L1D TLB 重填约 7333 万次，数据页表遍历约 75 万次，折合每千条指令约 15.4 次重填和 0.16 次遍历。另一次样本前端停顿约占周期 37%，后端约 40%，不能将其全部归因于内存。各轮均主动退出并确认 Panfrost 恢复。
