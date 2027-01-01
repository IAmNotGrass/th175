# 独立 PNG/GIF 解码 Worker 正常构建记录

日期：2027 年 1 月 2 日。输入源码：[37b1851e](https://github.com/IAmNotGrass/th175/tree/37b1851e7a29d7b368057fc1e943e4ab6f5114bf)。

本次正常编译实际发布使用的独立 [PNG/GIF 解码 Worker](https://github.com/IAmNotGrass/th175/blob/37b1851e7a29d7b368057fc1e943e4ab6f5114bf/tools/web_png_decoder.cpp) 及其公开依赖。遵循现有构建代码的普通 Worker 编译步骤，未运行完整游戏构建流程，也未改变生产源码。

## 依赖与结果

- Emscripten 7.0.1。
- SDL 3.4.2，由官方 Emscripten SDL3 port 获取及编译。
- GIFLIB 6.1.3，由既有 [公开依赖准备脚本](https://github.com/IAmNotGrass/th175/blob/37b1851e7a29d7b368057fc1e943e4ab6f5114bf/tools/prepare_giflib.py) 下载并通过固定 SHA-256 校验。

实际编译生成四个 GIFLIB C 源码对象，SDL3 端口构建成功（181 个输入），最终 Worker 链接退出码为 0。独立审查另行读取实际源码、依赖归档、日志与最终产物，核对文件身份及 WebAssembly 文件头。

| 文件 | 大小（字节） | SHA-256 |
| --- | ---: | --- |
| `png-decoder.wasm` | 502,949 | `df7286f7f3da7bae5ee7d7a9075c6cddd4b6fb512324dbd6df43cdf4abe06fec` |
| `png-decoder.mjs` | 20,741 | `35a7536f45592edb44e996be42f0b7b2a7e86e0639cce911833f9d9d6ea3c098` |

## 验收边界

本次证明该公开独立 Worker 可用正常工具链编译和链接，不使用游戏资源。没有运行生成的程序，也没有验证图像解码的运行行为、整游戏构建或历史文件字节一致。

不计新增历史字节匹配。
