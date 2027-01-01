# 独立现代 i386 C 链接环境验收

日期：2027 年 1 月 2 日。本记录延续[独立 SDL3 开发头编译验收](../normal-sdl3-i386-headers/README.md)中的 Debian i386 开发头环境；本次只链接自行编写的普通 C 文件，不链接 SDL，不启动生成的程序。

## 目标运行库和链接对象的来源

在隔离工作目录建立独立链接 sysroot。已有 `libc6-dev:i386` 和 `linux-libc-dev:all` 的版本与校验记录沿用上文。以下四个包均来自同一份经本机 Debian archive keyring 及 Sequoia `sqv` 验证的 Debian trixie 仓库索引；实际归档大小、SHA-256、Package、Version 和 Architecture 均核对一致。

| 包 | 版本 | 架构 | SHA-256 |
| --- | --- | --- | --- |
| `libc6` | `2.41-12+deb13u5` | i386 | `8b29b5d68814a9dd4cbc37e2ddbae7cef608e54083a369e6545d7fcca76e813b` |
| `libgcc-14-dev` | `14.2.0-19` | i386 | `d7e960c3c23fc017cb958ad7497bf1d2dce8a70fd6341614580c249cb5859265` |
| `libgcc-s1` | `14.2.0-19` | i386 | `a4c71fd856d2a48a7505a087b4186e3cca23f94603c05e3fb7c799b27e72f761` |
| `base-files` | `13.8+deb13u8` | i386 | `2dc84d8c449214ec5e968a15b4c5ebb3e00a394f04feb180dafe37036311be60` |

前两个运行时/开发版本分别与既有 glibc 开发头、当前 GCC 大版本一致，GCC 支持库两个包同一版本。所有包只经 `dpkg-deb -x` 提取；从实际 `base-files` 数据中复制发行方提供的 `lib -> usr/lib` 相对符号链接到隔离目录，以保持 Debian 正常路径布局。未改系统目录或包管理配置，也未执行维护脚本。

## 实测

测试源文件为 `tools/test_i386_link_environment.c`，通过标准 C `puts` 引用 libc 并在编译期检查 32 位指针。使用本机 GCC 14.2.0 的正常 `-m32`、独立 sysroot、该 sysroot 内 i386 GCC 支持目录及 i386 库目录，不关闭标准启动对象或默认库。编译和链接实际均退出 0。

| 静态验收项 | 实际结果 |
| --- | --- |
| 文件格式与架构 | ELF32，Intel 80386 |
| ELF 解释器 | `/lib/ld-linux.so.2` |
| 动态依赖 | `libc.so.6` |
| 实际链接器输入 | 20 条，全部在所选 i386 sysroot（除自写 C 文件产生的对象） |

未运行输出文件。此次不验证 SDL 库链接、完整游戏构建或运行，不证明历史原版编译器、ABI、行为或字节匹配。原始归档、sysroot 及二进制产物不入库。
