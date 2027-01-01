# 独立 Web 着色器工具正常构建记录

日期：2027 年 1 月 2 日。输入源码：[b9cf3cb](https://github.com/IAmNotGrass/th175/tree/b9cf3cb0ee619f9445368686d03e8c7fdfdd1fa5)。

## 本次实际完成

使用项目现有的公开 [构建脚本](https://github.com/IAmNotGrass/th175/blob/b9cf3cb0ee619f9445368686d03e8c7fdfdd1fa5/tools/build_web_shaders.py)和 [CMake 工程](https://github.com/IAmNotGrass/th175/blob/b9cf3cb0ee619f9445368686d03e8c7fdfdd1fa5/tools/web-shader/CMakeLists.txt)，在独立环境从官方公开发行版准备所需工具，并保留原工程指定的四个 Khronos 依赖版本及校验值。没有为通过而修改源码、构建脚本或编译规则。

| 工具 | 实测版本 |
| --- | --- |
| Emscripten | 7.0.1 |
| CMake | 3.31.6 |
| Ninja | 1.12.1 |

首轮在编译中因环境断连而中止，未作成功记录。重新取得公开输入后，本次从干净环境构建，Ninja 完成 271/271 项工作，原构建命令退出码 0，成功输出浏览器版和 Node 版独立着色器工具。独立审查者随后实际读取构建日志与产物，并重新核对文件身份及 WebAssembly 文件头。

## 产物

两个 WASM 内容相同，各为 5,325,293 字节，均为有效 WebAssembly 版本 1 文件。

| 文件 | SHA-256 |
| --- | --- |
| `shader-compiler.wasm` | `82470d74bf569fec9057459cfc79de17ea4cf571e47faff127f8eef97eb319be` |
| `shader-compiler-node.wasm` | `82470d74bf569fec9057459cfc79de17ea4cf571e47faff127f8eef97eb319be` |

分别生成的 JavaScript 包装器、依赖许可文件和工具元数据也存在。构建脚本记录 `embeddedGameAssets=false`。

## 验收边界

本次是公开源码的**正常独立着色器工具构建**，不是原版游戏 Windows 工程、不是整游戏 Web 构建，也没有执行生成的工具或游戏。它证明当前普通构建入口及公开依赖可以实际工作；不证明运行时着色器功能、原作者的历史工具链或整文件字节一致。

本次没有新增历史字节匹配。工程的正常构建、运行行为验收和历史字节证据继续分别记录。
