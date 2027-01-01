# 独立 i386 普通上游依赖共同链接验收

日期：2027 年 1 月 2 日。本记录只验证三个独立构建的公开上游共享库能否在一个普通现代 Debian i386 链接环境中被同一个自写 C++ 文件引用。不涉及项目本体、运行行为或历史目标。

## 从独立备份恢复

先前工作目录已清空。重新取回四份已保存的独立依赖/构建备份，实际逐份验证归档 SHA-256、ZIP 完整性及每个登记成员的 SHA-256。以既有 Debian archive keyring 再次验证保存的 InRelease，并核对对应 Packages 索引、目标包字段与归档摘要；在新的独立工作区仅提取已验证的目标包数据，不安装系统包，不使用 Arch 运行包。

三个恢复的共享库均与先前独立验收时的实际文件摘要一致：

| 版本 | SONAME | SHA-256 |
| --- | --- | --- |
| [SDL 3.4.16 无窗口配置](../normal-upstream-sdl3-i386/README.md) | `libSDL3.so.0` | `63d256198b30266b7ca94f9d060f0de7d64160a56b904b400b78d051c09a6b80` |
| [FreeType 2.10.4 独立配置](../normal-upstream-freetype-i386/README.md) | `libfreetype.so.6` | `b879e9da88a68a9e3f20a1329d26533deb942c6329a39ab5a7f65aa41afabb79` |
| [Squirrel 3.1 原版核心库](../normal-upstream-squirrel-i386/README.md) | `libsquirrel.so.0` | `c53b22c9a1bbb73a1f999306d47cd4cd7645ec7ff55b3f69168d721f97a727eb` |

从同样校验过的具名官方归档恢复三个公开头文件目录。本次 FreeType 使用官方源码归档里的公开头，没有再生对应 CMake 配置头；因此不声称验证实际项目的完整头配置或所有 ABI 细节。

## 实际共同链接

自写的 `tools/test_i386_upstream_libraries_link.cpp` 仅静态断言版本宏、32 位指针，并引用五个公开 API 的地址，不调用这些 API。

G++ 使用之前[独立验收的 i386 C++ 环境](../normal-i386-cxx-environment/README.md)，以正常 `-m32`、独立 sysroot、目标头目录和三个已核验共享库的明确路径编译及链接，未关闭标准链接机制。实际编译、链接均退出 0。独立静态验收确认：

- 输出为 ELF32 Intel 80386，动态解释器 `/lib/ld-linux.so.2`。
- 直接动态依赖为 `libSDL3.so.0`、`libfreetype.so.6`、`libsquirrel.so.0` 和 `libc.so.6`。
- 实际链接器符号跟踪把 SDL_GetVersion、FT_Init_FreeType、FT_Done_FreeType、sq_open、sq_close 分别定位到三个具体恢复的共享库，普通示例保留全部五个动态引用。
- 实际头文件跟踪 133 条，均来自三个公开上游头目录、独立 Debian i386 sysroot 或 GCC 自带头；实际链接输入 25 条，均来自独立目标 sysroot、三个核验共享库及自写文件生成的对象。

未执行输出文件，未调用任何库函数、加载字体、创建运行中的 VM、读取脚本或游戏数据。此验收只证明三个特定现代独立构建共享库共同普通链接及备份可恢复性，不能替代项目锁定的 Arch SDL3 运行库，不能证明实际游戏、历史工具链、完整 ABI、行为或任何新增历史匹配。原始归档、sysroot、共享库及示例二进制不加入仓库。
