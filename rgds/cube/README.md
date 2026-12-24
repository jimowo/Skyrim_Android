# RG DS D3D9 立方体

在 BananaOS 0.8.1 普通版的 Ports 中选择 Skyrim Cube。应看到深蓝背景、六面不同颜色的立方体旋转，约 15 秒后返回。若 SDL 识别手柄，也可同时按 Start 和 Select。启动器需要已安装的 Peel3DS 及匹配的驱动。不要和其他 GPU 程序同时启动。

本机 PowerShell 在仓库根目录运行以下命令。构建沿用 ../cross 的同级 rgds-sdk，还需 sysroot/include 下的 xf86drm.h、xf86drmMode.h、libdrm 头以及 sysroot/lib/libdrm.so（本次使用 Debian libdrm-dev 2.4.114 和掌机 libdrm.so.2）。部署仅更新专用的三个测试文件，并校验 SHA-256。

示例中的 "rgds.local" 请替换为掌机实际主机名或 IP。

```powershell
./rgds/cube/build.ps1
./rgds/cube/deploy.ps1 -Device root@rgds.local
```

SSH 运行 bash "/roms/ports/Skyrim Cube.sh" --offscreen 可测试 60 帧，无需接管 DRM master，仍会临时切换 GPU 驱动。上屏测试需从菜单启动，让 BananaOS 释放显示设备。日志位于 /roms/ports/skyrim-cube/test.log 和 cube_d3d9.log。驱动恢复用 Peel 的 watch 和 restore。

## 验证范围

应用通过 Direct3DCreate9 创建 HAL 设备，D24S8 深度测试，顶点在 CPU 上旋转和投影，每帧 DrawPrimitiveUP 提交 12 个三角形。DXVK 生成着色器，在 Mali 上光栅化。测试和 RG DS 游戏构建共享 ../display，定义 RGDS_DMABUF，以 SDL dummy 窗口提供尺寸，跳过 SDL Vulkan Surface。Present 刷新并同步 DXVK，借用其 Vulkan 队列，把后缓冲图像复制到导入的 DRM DMA-BUF，恢复图像布局。首帧设定 DSI-2，之后两块缓冲按 page flip 完成事件交替使用。程序每帧抽样 4800 个像素，前 3 帧及每 30 帧核对一次 CRTC。

专用 DXVK 限定单设备、单交换链、640×480 输出、无 MSAA。离屏测试还会重置到 480×360 和 640×360 后切回。每帧同步等待 GPU 空闲，未验证重置、缩放、纹理、完整游戏着色器及异常退出。后台 FPS 不含屏幕刷新等待。

## 普通版实测记录

2026-12-22，BananaOS 0.8.1，Mali-G52。第一次前台测试在 Vulkan 初始化后才打开 card0，未取得 DRM master，失败后恢复 Panfrost。将打开 card0 提前到 SDL 初始化前，第二次通过。菜单未刷新时临时借用已收录的 Skyrim Triangle.sh 启动，启动后恢复该入口并核对 SHA-256，所以 BananaOS 日志显示 Triangle。回到主界面等待重新扫描后可选独立的 Skyrim Cube。

DSI-2 连接器 76，CRTC 72，缓冲 77/78。15013 ms 共 895 帧，59.62 FPS，894 次画面采样变化及 894 次翻页事件，32 次 CRTC 检查通过。退出码 0，菜单 276 ms 返回。Panfrost 已重新绑定，双屏均启用，菜单恢复 powersave。见 ../logs/cube.log 和 ../logs/cube-restore.txt。结果基于硬件状态和像素采样，未做屏幕目视确认。
