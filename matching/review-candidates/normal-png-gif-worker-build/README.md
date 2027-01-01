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

## 独立浏览器运行验收（同日补充）

另使用上表原有的两个产物和未修改的公开 Worker 包装器，在官方 Chrome for Testing 159.0.8154.112 headless Chromium 中执行三个普通用例。浏览器 sandbox 保持启用；HTTP 服务仅绑定本机 loopback；输入由测试脚本自行生成。

- 1×1 RGBA PNG：输出 `[17, 93, 201, 255]`。
- 同一 PNG 声明错误的 2×1 尺寸：返回 `null`。
- 1×1 GIF89a：输出 `[23, 118, 201, 255]`。

三个用例实际通过（退出码 0）。可用安装了 Python Playwright、具有正常 sandbox 的 Chromium 环境重跑：

```sh
python tools/test_image_worker_browser.py --decoder-dir <独立解码器产物目录>
```

也可通过 `--browser-executable` 指定已安装的 Chromium。测试不需要任何游戏文件、原始图像、多帧 GIF 或原版运行环境；仅覆盖上述独立 Worker 行为，不计新增历史字节匹配。
