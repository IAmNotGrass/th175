# GIFLIB 6.1.3 独立普通 i386 构建与链接

项目的 Linux 32 位普通构建说明列有 GIFLIB。本记录只验证一个独立的现代 Debian i386 官方上游库，不构建或运行项目。

## 上游与构建

- [官方具名发布 6.1.3 下载入口](https://sourceforge.net/projects/giflib/files/giflib-6.1.3.tar.gz/download) 实际取得 470,579 字节，SHA-256 为 `b65b66b99f0424b93525f987386f22fc5efb9da2bfc92ad4a532249aaffbab0e`，与项目固定及[发布方归档详情](https://sourceforge.net/projects/giflib/files/giflib-6.x/giflib-6.1.3.tar.gz/download) 一致。MIT 许可，`COPYING` SHA-256 为 `ed5d90cb4a041bddad679470a071302ab05ae5d0ec2cf8f9c97ad7b2708751e6`；不声称独立验证了归档发布者签名。
- 仅从归档提取普通上游 Makefile、版本脚本、许可及其库目标的 8 个 C 文件和 3 个头，共 14 个具名文件；实际编译前后 14 个摘要均未变化。没有提取图像、测试素材或项目资产。
- 采用上游 Makefile 的独立 `libgif.so` 目标，保留其默认 `-std=gnu99 -fPIC -Wall -O2`，用 GCC 14.2 和[先前核验的独立 Debian i386 工具链/sysroot](../normal-i386-upstream-integration/README.md) 编译，附加头与链接输入跟踪。未调用上游 all、check、install 或任何实用程序。
- 实际 8 个对象和共享库编译链接完成，退出 0；直接检查共享库为 ELF32 Intel 80386，SONAME `libgif.so.7`，直接依赖 `libc.so.6`，大小 51,332 字节，SHA-256 `97e67127cf5fdc09c53b833ff1630a4b7c8a09d90cfe86e64691ab3e814135ab`。首次并行构建的头跟踪输出有交错行，因此另以相同参数、独立同源文件副本串行复编，得到字节完全相同的共享库。串行实际完整头路径 707 条（上游 19、目标 sysroot 678、GCC 自带头 10），链接输入 26 条（上游 8 个对象、目标 sysroot 18）；没有其他路径。串行复编的上述 14 个源文件摘要同样未改变。

## 自写地址链接验收

`tools/test_i386_giflib_link.c` 静态断言 32 位指针与 6.1.3 头版本，只持有三个公开 API 的地址，并不调用它们。使用同一固定现代 i386 C compiler/sysroot 普通编译，直接传入此次生成的独立共享库；不用其他库替代，不运行输出。

实际编译、链接分别退出 0。共享库、普通示例对象和最终示例 ELF 均为 ELF32 Intel 80386。最终 ELF 的直接依赖为 `libgif.so.7`、`libc.so.6`；`GifErrorString`、`GifMakeMapObject`、`GifFreeMapObject` 在普通示例中均为动态导入且实际链接器定义来源全部指向此次生成的共享库。示例头跟踪 3 条，链接输入 21 条，均来自已核验目标 sysroot、该上游或自写对象。最终示例 ELF 15,148 字节，SHA-256 `9862c8fd0eed8eaaca0ea73e18e79934084ce8ab3dbc8e25eab80057ab2dc678`。

未执行输出、调用任何 GIF API、创建/加载/解码图像、测试游戏或接触历史目标。此记录不等于真实项目的构建配置、GIF 行为、运行 ABI、原始工具链或任何历史字节匹配。上游归档、构建产物与证据文件不加入仓库。
