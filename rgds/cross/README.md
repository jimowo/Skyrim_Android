# RG DS ARM64 Linux 编译对照

Windows PowerShell 7，在 skyrim-rgds 根目录运行。使用已安装的同级目录 rgds-sdk、skydream。build.ps1 -Fresh 刷新 CMake 配置，普通执行增量构建。verify.ps1 通过已信任的 SSH 连接在 /tmp 运行，结束后清理测试文件，不切换 GPU。

示例中的 "rgds.local" 请替换为掌机实际主机名或 IP。

```powershell
./rgds/cross/build.ps1 -Fresh
./rgds/cross/verify.ps1 -Device root@rgds.local
```

## 版本及目录

- skyrim-rgds fe5e097。新增独立 CMake 工程，直接编译 runtime 和 android/app/jni/dxvk，避免使用 Windows 宿主的 sdl2-config。产物 current/liblb_runtime.a、current/dxvk/libdxvk_d3d9.so。
- [Skydream](https://github.com/meizfl/skydream/tree/ecf814f58292d70ad5cfb19a5c61b5d8d8006a4a) 完整克隆。使用 desktop 入口，LB_BUILD_GAME、SKYDREAM_FFMPEG、SKYDREAM_SKSE 关闭。上游关闭 SKSE 时重设 SOURCES 会漏掉 F3DAudio.c，sky.cmake 在构建目录补入并归档，未修改参考仓库。产物 sky/libsky_runtime.a、sky/libskydream_host.a、sky/dxvk/libdxvk_d3d9.so、sky/skydream_host_smoke。
- 以上产物路径均相对 rgds-sdk。工具按目录隔离。ziglang/zig.exe 为 Zig 0.13.0，目标 aarch64-linux-gnu.2.28，掌机 glibc 2.41。tools 是 python -m pip install --target tools cmake==3.31.6 ninja==1.11.1.4 pyelftools 的输出。使用 Zig 提供的 glibc ABI 和 libc++，没有安装完整 BananaOS Buildroot SDK。
- sysroot/include/SDL2 来自 SDL release-2.32.10 的 include，sysroot/include/vulkan 来自 skydream/third_party/dxvk/include/vulkan。sysroot/lib/libSDL2.so 是掌机 /usr/lib/libSDL2-2.0.so.0 的链接副本，libvulkan.so 来自 /data/store/apps/peel3ds/runtime/vulkan/g29p1-7.2.7-banana/lib/libvulkan.so.1。仅本地使用，不随包分发。更换固件需重新核对路径及 ABI。

## 差异与实测

git diff --no-index --stat 对比两边 runtime 有 57 个文件变化，DXVK 目录有 20 个文件变化（含非源码）。Skydream 将平台内存与文件操作抽到 host.c，增加音视频、手柄和嵌入式游戏映像支持。DXVK 交换链改动包含按可绘制窗口大小处理黑边，仍走 SDL Vulkan Surface。两套均没有接入本项目的 DMA-BUF 三角形后端。

普通版 7.2.7-banana 实测，当前运行时 24 个对象，Skydream 49 个对象另加 host 库。两份裁剪调试信息后的 DXVK 均为 AArch64 ELF，在独立进程通过 dlopen 和两个工厂符号查找。当前版直接依赖 libvulkan.so.1，Skydream 无该直接依赖，后续仍要提供 Vulkan 加载器。Skydream host 测试通过稀疏 4 GiB 虚拟地址预留、页面回收、16 线程、路径与磁盘检查。该结果不代表 4 GiB 物理内存可用。

尚未调用 D3D9 工厂或创建设备。下一步先检查 SDL KMSDRM 实例扩展查询，再做无窗口设备创建和离屏渲染。完整 Skydream 还需要匹配的自有游戏生成代码、FFmpeg 及原生着色器库等，静态归档不能直接启动。
