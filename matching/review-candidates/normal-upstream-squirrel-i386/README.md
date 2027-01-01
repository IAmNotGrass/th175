# 独立上游 Squirrel 3.1 i386 核心库构建与普通链接验收

日期：2027 年 1 月 2 日。此记录只验证公开的 Squirrel 3.1 原版开源核心库在独立现代 Debian i386 环境中的普通构建，以及自写 C++ 示例调用两个公开 C ABI 符号的链接。不加载、运行或解释脚本，不涉及游戏数据和任何历史目标。

## 原版来源与构建配置

- [项目官方 3.1 stable 具名发行归档](https://sourceforge.net/projects/squirrel/files/squirrel3/squirrel%203.1%20stable/) `squirrel_3_1_stable.tar.gz`，实际下载 SHA-256 `4845a7fb82e4740bde01b0854112e3bb92a0816ad959c5758236e73f4409d0cb` 与项目公布摘要完全一致。
- 作者官方 [v3.1 标签](https://github.com/albertodemichelis/squirrel/releases/tag/v3.1) 指向提交 `c52b25d864400197fa4d64c46254d8b1de06c2fa`。该 Git 标签和提交未签名；本次也未验证具名归档的发行 PGP 签名。对照归档与固定提交的两个 CMake 文件、`include/squirrel.h` 和 `COPYRIGHT`，四个文件除 CRLF/LF 外完全相同；不声称两种发行形式的全树相同。
- 采用原样归档中的官方 CMake 目标 `squirrel`（shared core）。使用 CMake 3.31.6、GNU Make、GCC/G++ 14.2.0 与[独立目标 Debian i386 C/C++ 环境](../normal-i386-cxx-environment/README.md)，通过正常 `-m32` 编译并使用原项目的 Release 设定。只构建核心共享库，不构建 `sq` CLI；没有手动定义 `_SQ64`，未修改上游 CMake 或源码。
- 构建后对具名归档中 84 个普通文件逐项核对，0 修改、0 多余文件、0 缺失。保留上游 MIT 版权与许可。

## 实际独立结果

配置、正常构建和普通外部示例编译/链接均实际退出 0（有现代编译器的非致命警告，无源码改动）。

| 项目 | 实际结果 |
| --- | --- |
| 核心库 | `libsquirrel.so.0.0.0`，399,268 字节 |
| SHA-256 | `c53b22c9a1bbb73a1f999306d47cd4cd7645ec7ff55b3f69168d721f97a727eb` |
| 库格式 | ELF32 Intel 80386 shared object |
| SONAME | `libsquirrel.so.0` |
| 动态依赖 | `libstdc++.so.6`、`libm.so.6`、`libc.so.6` |
| 编译及库链接来源 | 12 条核心编译命令均含 `-m32`、无 `-D_SQ64`；30 条实际链接输入均在普通构建输出或独立目标 sysroot 中 |

自写的 `tools/test_squirrel_i386_library_link.cpp` 只引用 `sq_open`、`sq_close`，静态检查头文件版本宏为 310 和 32 位指针。实际 ELF32 示例含两个动态引用，动态依赖为 `libsquirrel.so.0`、`libc.so.6`；实际示例 2 条头文件跟踪和 23 条链接输入均在预期范围。

未执行示例、未创建运行中的 VM、更未加载或解释任何脚本；这不验证脚本行为、项目对 Squirrel 的具体修改、历史工具链或原游戏字节匹配。源归档、共享库及示例二进制不加入仓库。
