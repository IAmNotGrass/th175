# 四个独立上游库的普通 i386 同时链接

项目 Linux 32 位开发说明列出的 SDL3、FreeType、Squirrel 和 GIFLIB 四个上游库，均已在同一现代 Debian i386 目标环境分别完成独立普通库构建。这里一次链接四个已确认产物，只验证普通链接共存。

| 独立构建 | SONAME | 实际文件 SHA-256 |
| --- | --- | --- |
| [SDL 3.4.16 无窗口配置](../normal-upstream-sdl3-i386/README.md) | `libSDL3.so.0` | `63d256198b30266b7ca94f9d060f0de7d64160a56b904b400b78d051c09a6b80` |
| [FreeType 2.10.4 独立配置](../normal-upstream-freetype-i386/README.md) | `libfreetype.so.6` | `b879e9da88a68a9e3f20a1329d26533deb942c6329a39ab5a7f65aa41afabb79` |
| [Squirrel 3.1 干净上游核心库](../normal-upstream-squirrel-i386/README.md) | `libsquirrel.so.0` | `c53b22c9a1bbb73a1f999306d47cd4cd7645ec7ff55b3f69168d721f97a727eb` |
| [GIFLIB 6.1.3 官方上游库](../normal-upstream-giflib-i386/README.md) | `libgif.so.7` | `97e67127cf5fdc09c53b833ff1630a4b7c8a09d90cfe86e64691ab3e814135ab` |

四个文件实际摘要全部重新核对；已有 [Debian i386 目标 sysroot](../normal-i386-upstream-integration/README.md) 的具名 InRelease 以已知 Debian archive keyring 再次验签，生成的 Release 与已核验保存件逐字节一致。沿用此前同一环境与公开上游头目录；FreeType 仍使用归档公开头而未重生项目完整配置头。

新自写 `tools/test_i386_all_upstream_libraries_link.cpp` 静态断言四个版本宏与 32 位指针，仅持有八个公开 API 的地址。G++ 14.2 使用 `-m32`、该独立 sysroot 及明确的目标 C/C++ 头目录，链接命令显式传入四个上述 DSO。实际编译及链接均退出 0。独立静态检查显示：

- 普通对象及最终 ELF 是 ELF32 Intel 80386，动态解释器 `/lib/ld-linux.so.2`；最终 ELF 15,600 字节，SHA-256 `e7f78caf727e78c6340fa08b4f1690138e58056f7bca01605d83906713c32451`。
- 直接动态依赖为表中四个 SONAME 与 `libc.so.6`，没有任何一组被链接器丢弃。
- 八个实际动态导入是 SDL_GetVersion、FT_Init_FreeType、FT_Done_FreeType、sq_open、sq_close、GifErrorString、GifMakeMapObject 与 GifFreeMapObject；链接器逐个定位到上表四个具体已核验产物（SDL 导入带版本后缀）。
- 完整编译头路径 138 条：原三组上游 24、GIFLIB 上游 1、目标 sysroot 111、GCC 自带 2。实际链接输入 26 条：上述四个 DSO、目标 sysroot 21、自写对象 1。无其他路径。

未执行任何产物、调用库 API、载入字体、启动 VM、执行脚本或读取/解码图像。这个独立验证仅说明所选现代普通配置的四库共同链接，不证明项目完整 native 构建、运行行为、项目实际 ABI、所需 Arch SDL 真实性、历史 Windows 编译方式或任何新增字节匹配。
