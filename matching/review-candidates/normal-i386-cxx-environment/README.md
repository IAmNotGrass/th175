# 独立现代 i386 C++ 标准库编译与链接验收

日期：2027 年 1 月 2 日。在[普通 i386 C 链接验收](../normal-i386-link-environment/README.md)的独立 Debian 环境上，新增同一 GCC 版本的 i386 标准 C++ 库，仅用自行编写的普通 C++ 文件验证编译和默认标准库链接，不运行输出。

## 依赖增量

沿用前述已由 Debian archive keyring 和 Sequoia `sqv` 验证过的 trixie InRelease、Packages 索引及基础 i386 sysroot。实际核验以下两个 Debian 包的归档大小、SHA-256、Package、Version 和 Architecture；只在新工作目录提取，不安装系统包或执行维护脚本。

| 包 | 版本 | 架构 | SHA-256 |
| --- | --- | --- | --- |
| `libstdc++-14-dev` | `14.2.0-19` | i386 | `0a00995164a90062dda06b7169b22986f23c5e497805e513d6a82db84484dc43` |
| `libstdc++6` | `14.2.0-19` | i386 | `b6020260b92a97ac33ae58a73b16f3ab31fed7632e9b861f7cd5fc393facd6ed` |

## 实测

测试源文件为 `tools/test_i386_cxx_environment.cpp`，使用标准 C++ 的 `std::string` 和 `std::cout`，在编译期检查 32 位指针。使用本机 G++ 14.2.0，`-m32` 及普通独立 sysroot；为排除宿主默认 C++ 头搜索路径，使用 `-nostdinc++` 后显式选择 sysroot 提供的真实目标 C++ 标准头、i386 专用标准头和 backward 目录。不关闭正常标准库链接或启动对象。编译和链接实际均退出 0。

| 静态验收项 | 实际结果 |
| --- | --- |
| 文件格式与架构 | ELF32，Intel 80386 |
| ELF 解释器 | `/lib/ld-linux.so.2` |
| 动态依赖 | `libstdc++.so.6`、`libgcc_s.so.1`、`libc.so.6` |
| 编译头文件跟踪 | 237 条，均来自独立目标 sysroot 或本机 GCC 自带头 |
| 链接器输入 | 23 条，均在独立目标 sysroot（除自写 C++ 文件产生的对象） |

其中架构专用 `bits/c++config.h` 明确来自 i386 sysroot。未运行输出文件；未验证 SDL 自身链接、实际项目编译、历史编译器 ABI、原版行为或字节匹配。原始归档、sysroot 和编译产物不入库。
