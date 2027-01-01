# 独立 SDL3 开发头 32 位编译记录

日期：2027 年 1 月 2 日。此记录只验证一个自行编写的普通 C 文件使用官方 SDL3 开发头及明确的 32 位标准开发头环境编译为目标文件，不涉及游戏源码、资产、链接或运行。

## 依赖来源与实测

- SDL 3.4.16 的[具名官方发行源码归档](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.16)，`SDL3-3.4.16.tar.gz`。实际下载字节与官方公布的 SHA-256 `7322236cd12090c3eb40b9728be4d49c76f66ad17d04369584d4ecad5cf77c68` 一致；只从中提取开发头及许可。未独立验证 SDL 发行方的另附 PGP 签名。
- GCC 14.2.0 和同一批 Debian trixie 仓库中的 i386 开发头。仓库 InRelease 通过本机 Debian archive keyring 及 Sequoia `sqv` 签名检查；按签名后的 Release 中的 SHA-256 核对相应 Packages 索引，再按索引核对以下归档字节。只在独立工作目录提取包内容，没有系统安装、配置改动或维护脚本执行。

| Debian 依赖 | 版本 | 架构 | SHA-256 |
| --- | --- | --- | --- |
| `libc6-dev` | `2.41-12+deb13u5` | i386 | `e78c6c77e7752d62a7dddb50d0b634545f2e444d9165c53fc2e0b8abbebe0b65` |
| `linux-libc-dev` | `6.12.117-1` | all | `8b4848725a2705e5b1612f2135c44300716690ba762368ab87df127e9a5ed416` |

## 独立编译结果

使用本仓库 `tools/test_sdl3_headers_compile.c` 所示独立 C 文件：

| 环境 | 实际结果 |
| --- | --- |
| 当前普通 64 位头文件环境 | 编译退出 0；ELF64 x86-64 relocatable |
| 未准备独立标准开发头的当前 32 位环境 | 编译失败，缺少 `bits/libc-header-start.h` |
| 定位到上述独立 i386 开发头环境 | 编译退出 0；ELF32 Intel 80386 relocatable |

独立 32 位编译时用编译器的正常 `-m32`、`--sysroot` 参数和官方 SDL include 目录；实际 GCC 头文件跟踪记录共 47 条，全部来自独立 i386 sysroot、官方 SDL 头或本机 GCC 自带的头文件，未使用宿主的 `/usr/include` 普通 libc 头。

这些结果只确认现代 GCC 和官方 SDL 3.4.16 的普通 32 位编译前置能力，不证明实际项目使用了该环境、32 位 SDL 运行库链接、完整原生构建、运行行为或历史字节匹配。未将编译产物、二进制发行包或游戏文件加入仓库。
