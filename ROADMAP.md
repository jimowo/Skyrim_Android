# Skyrim 移植路线图 · Anbernic RG DS / BananaOS

目标是在普通版 RG DS 上从 PortMaster 启动《上古卷轴 V：天际》2011 PC 版，使用双摇杆游玩，在上屏显示游戏，下屏提供快捷操作，并支持简体中文。

**当前状态**：方案设计，基于上游 `93a5eb5`。尚未完成 ARM64 Linux 构建或实机测试。首个里程碑是让 RG DS 显示一个 Vulkan 测试画面，并能可靠返回 BananaOS 菜单。

## 1. 先验证显示和驱动

[BananaOS 的 RG DS 配置](https://github.com/Bananalinux/BananaLinux/blob/main/buildroot/configs/banana_rgds_defconfig)采用 AArch64、glibc、Panfrost 和 SDL2 KMSDRM。[EasyPSP 的适配记录](https://github.com/Bananalinux/BananaLinux/pull/396)和 [EasyCast 的 640×480 修复](https://github.com/Bananalinux/BananaLinux/commit/0a4cc32ac3af538f86ea56aaf83641f44959eb30)提供了按应用加载 Mali Vulkan 的先例。两者能运行，仍需单独验证 DXVK 所需特性。

- [ ] 记录机型、BananaOS 版本、内核、可用内存、DRM 接口和两块屏幕的方向。区分普通版与 Plus 的测试结果。
- [ ] 核对驱动模块与运行内核的兼容性。参考 [EasyPSP](https://github.com/artmanul7/easypsp) 的启动流程，优先复用设备上已有且许可允许使用的运行库。版本不匹配时停止加载并显示原因。
- [ ] 枚举硬件 Vulkan 设备、队列、格式、扩展及特性，对照仓库内 DXVK 的实际要求。验证 DRM/KMS 呈现路径，排除软件渲染。
- [ ] 在上屏以 640×480 连续呈现测试画面，再运行最小 D3D9 示例。分别测试正常退出、菜单强制退出和程序崩溃后的[驱动恢复](https://github.com/Bananalinux/BananaLinux/commit/4d953813ad0818b276349f9dc22762011da29202)。

**通过条件**：连续三轮启动和退出后菜单仍有硬件加速，日志列出 GPU、驱动、扩展及呈现结果。若失败，先区分驱动、显示和 DXVK 的问题，再评估 PanVK 或核查上游是否提供可复用的 GLES 后端。

## 2. 构建 ARM64 Linux 版本

- [ ] 在 Linux 或 WSL2 上以 [desktop/build.sh](desktop/build.sh) 和 [desktop/run.sh](desktop/run.sh) 为基线，记录工具链、依赖和本地生成步骤。
- [ ] 使用与 BananaOS 匹配的 Buildroot 工具链和 sysroot，调整 CMake、Makefile 与链接路径，检查架构假设和 Android 专用接口。
- [ ] 用自有 Steam 经典版 1.9.32.0.8 验证资源加载。分别核对生成代码和启动游戏所需文件，避免将 APK 的文件要求套用到 Linux。首轮关闭 DLC、模组和高清材质。

**通过条件**：实机进入主菜单，加载室内存档，验证音频、移动、保存、退出和再次读档。

## 3. 双摇杆与双屏

- [ ] 用 SDL2 记录手柄映射，校准双摇杆死区、轴方向和视角灵敏度。允许交换确认键、取消键和反转 Y 轴。
- [ ] 首先实现仅用实体键即可游玩，再加入下屏触控。下屏失效时保留单屏模式。

| 输入 | 初始映射 |
| --- | --- |
| 左摇杆 / 右摇杆 | 移动 / 视角 |
| 十字键 | 收藏夹与快捷物品 |
| A / B | 交互、确认 / 角色菜单、返回 |
| X / Y | 收拔武器 / 跳跃 |
| L1 / R1 | 冲刺 / 龙吼 |
| L2 / R2 | 左手攻击或格挡 / 右手攻击 |
| Start / Select | 暂停 / 切换视角 |
| 下屏 | 地图、背包、魔法、药水和快捷存档入口 |

**通过条件**：可用双摇杆完成探索、战斗和菜单操作。触控只触发对应动作，合盖恢复后无卡键或屏幕错位。

## 4. 中文与性能

- [ ] 对照英文基线测试自备 LE 简体中文补丁。按 Strings 文件后缀选择语言，检查 Interface 字库、菜单、字幕、任务文本和存档名，记录缺字与截断。
- [ ] 比较原生 640×480 与 480×360 放大输出。以低纹理、关闭抗锯齿、减少阴影和草地为起点，逐项记录画质和帧时间变化。
- [ ] 在同一存档的室内、城镇、野外战斗场景记录平均帧率、1% 低帧、峰值内存、温度和崩溃日志。30 FPS 为测试目标，发布实测值。

**通过条件**：连续游玩 30 分钟，完成场景切换和中文存档读写，报告性能瓶颈及推荐配置。

## 5. PortMaster 打包与发布

- [ ] 设计入口 `ports/Skyrim.sh`，在 `ports/skyrim/` 下分离运行库、gamedata、配置、存档和日志。启动前检查依赖，缺文件时列出路径。
- [ ] 验证全新安装、升级保留存档、卸载和异常退出恢复。提供中文安装说明、兼容性表和故障排查步骤。
- [ ] 按[上游许可](LICENSE.md)及第三方条款审查发布内容。仅发布允许分发的脚本、补丁和工具。游戏文件、由游戏生成的代码与二进制、汉化资源及专有驱动均不随包分发。

**通过条件**：另一台普通版 RG DS 可按文档用自有游戏文件复现安装、启动、存档和退出流程。
