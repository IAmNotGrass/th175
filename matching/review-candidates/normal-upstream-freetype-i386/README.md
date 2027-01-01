# 独立上游 FreeType 2.10.4 i386 构建与普通链接验收

日期：2027 年 1 月 2 日。本记录仅验证未修改的官方 FreeType 开源库在现代 Debian i386 环境中的普通构建和独立 API 示例链接；不加载字体、不执行任何输出，不涉及其他历史 Windows 工具链或原版工程。

## 上游来源与配置

- 官方 [FreeType 下载入口](https://freetype.org/download.html) 和 [2.10.4 发行归档](https://sourceforge.net/projects/freetype/files/freetype2/2.10.4/)。实际 GNU Savannah `freetype-2.10.4.tar.xz` 的 SHA-256 与项目官方发布的 `86a854d8905b19698bbc8f23b860bc104246ce4854dcea8e3b0fb21284f75784` 一致；该版本另有 detached PGP 签名，但本次没有建立其签名者的独立信任，也不声称验签。按上游 FTL/GPLv2 等实际授权及额外许可保留声明。
- 使用 CMake 3.31.6、GNU Make、GCC 14.2.0 和前述[经过验证的独立现代 Debian i386 环境](../normal-i386-cxx-environment/README.md)，不修改上游源码。
- [该版本官方 CMake 代码](https://github.com/freetype/freetype/blob/VER-2-10-4/CMakeLists.txt) 支持 shared library；本次启用 `BUILD_SHARED_LIBS`，按官方配置项 `CMAKE_DISABLE_FIND_PACKAGE_*` 明确禁用外部 ZLIB、BZip2、PNG、HarfBuzz、BrotliDec，避免误用宿主库。这里是自包含的独立构建配置；内部 gzip 支持与其他选项不等同完整原始生产配置。

归档和完成构建后的源码树 795 个普通文件内容逐项一致，0 修改、0 缺失、0 额外文件。配置和正常构建实际均退出 0。

## 实际独立结果

| 项目 | 结果 |
| --- | --- |
| 库文件 | `libfreetype.so.6.17.4`，920,540 字节 |
| SHA-256 | `b879e9da88a68a9e3f20a1329d26533deb942c6329a39ab5a7f65aa41afabb79` |
| 库格式 | ELF32 Intel 80386 shared object |
| SONAME / NEEDED | `libfreetype.so.6` / `libc.so.6` |
| 编译与库链接来源 | 40 条编译命令均含 `-m32`；58 条库链接输入均在独立目标目录或本次普通构建输出中 |

用自写的 `tools/test_freetype_i386_library_link.c` 作为独立普通示例，只引用 `FT_Init_FreeType`、`FT_Library_Version` 和 `FT_Done_FreeType`，不加载任何字体。实际外部编译/链接均退出 0；ELF32 示例的动态依赖为 `libfreetype.so.6`、`libc.so.6`，三个 API 均由新建共享库导出，示例存在对应动态引用。实际头文件跟踪 65 条、链接输入 21 条，均属于预期上游、独立目标编译器环境或本次产物。

未执行示例，故不宣称测得了运行时版本、任何字体的输出或完整依赖兼容性；没有验证历史 FreeType 构建参数、Windows 或原游戏，更不计新增历史字节匹配。归档、共享库及示例二进制不加入仓库。
