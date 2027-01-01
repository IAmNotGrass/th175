# 独立上游 SDL3 32 位无窗口构建与链接验收

日期：2027 年 1 月 2 日。此记录验证官方 SDL3 源代码在独立现代 Debian i386 环境中的无窗口构建及普通独立 C 示例的链接能力。它**不是**项目原生 Arch 运行库的替代，也不验证桌面后端、游戏或历史目标。

## 正常上游构建

- [官方 SDL 3.4.16 具名源代码归档](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.16) SHA-256 `7322236cd12090c3eb40b9728be4d49c76f66ad17d04369584d4ecad5cf77c68`，实际与官方公布值一致。使用原样解包的上游源码；独立审查逐一核对归档与工作源树的 2,183 个普通文件，未发现内容修改、缺失或额外文件。
- Kitware [CMake 3.31.6 Linux x86_64 官方发行](https://github.com/Kitware/CMake/releases/tag/v3.31.6)，SHA-256 `5a1133ff103c71eb5120e2cc3de922733e7d8a26a98ae716397e8676adb367bf` 与官方公布摘要一致，实际读回版本；本次未独立验证发行 PGP 签名。
- GNU Make 4.4.1、GCC 14.2.0 和前述[独立 Debian i386 C/C++ 环境](../normal-i386-cxx-environment/README.md)。CMake 使用独立 i686 sysroot、目标库和头文件搜索，以及正常 `-m32` 编译链接。

SDL 官方[对应版 CMake 文档](https://github.com/libsdl-org/SDL/blob/release-3.4.16/docs/README-cmake.md#cmake-fails-to-build-without-x11-or-wayland-support) 明确支持不需要窗口的 `SDL_UNIX_CONSOLE_BUILD=ON`。本次构建采用该独立配置，关闭 X11、Wayland、KMSDRM、OpenGL、OpenGLES、Vulkan 及测试和示例目标；启用 shared library，不构建 static library。实际探测启用 dummy/offscreen 视频和 disk/dummy 音频，没有 GPU 或 render 驱动。

## 实际结果

CMake configure 与正常 GNU Make 构建均退出 0，实际生成 `libSDL3.so.0.4.16`（3,162,712 字节）：

- ELF32 Intel 80386 shared object，SONAME `libSDL3.so.0`。
- 动态依赖 `libm.so.6` 和 `libc.so.6`；实际导出 `SDL_GetVersion`。
- SHA-256 `63d256198b30266b7ca94f9d060f0de7d64160a56b904b400b78d051c09a6b80`。
- 243 条编译命令均含 `-m32`，显式 include 路径均属于上游源码、独立构建目录或目标 sysroot。
- 仅启用 GNU linker 输入跟踪，重新走同一个正常 CMake 链接，退出 0，生成库的 SHA-256 与首次完全一致。实际 238 条链接输入：218 条独立构建目录、20 条独立目标 sysroot，未混入其他目标库。

用自写的 `tools/test_sdl3_i386_library_link.c` 作为普通外部示例，实际编译和正常动态链接均退出 0，并静态确认该示例确实引用 `SDL_GetVersion` 导出符号。最终 ELF32 的动态依赖包括 `libSDL3.so.0` 和 `libc.so.6`。编译跟踪 47 条头文件，链接跟踪 21 条输入，均来自对应上游/独立目标环境/普通 GCC 或本次产物。

未运行示例和 SDL 库；未验证窗口、渲染、设备、游戏或历史行为。上述构建没有使用 Arch runtime 包，其未完成签名信任的状态另行保留。本次不计原版历史字节匹配，不把归档、sysroot、共享库或测试二进制加入仓库。
