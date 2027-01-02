# 开发与构建

[README](../README.md) · [移植计划](../PLAN.md) · [启动器验收](../notes/30-launcher-gate.md) · [第三方依赖维护规则](DEPENDENCY_POLICY.md)

本项目当前希望验收的是原作者正式公告的最新 PC 版本（本次核对为 [1.15，2023-03-01](https://tasofro.net/log2023.html)）；其具体 Steam 构建身份，以及既往匹配统计是否对应这一版本，尚未独立确认。

## 依赖

| 依赖 | 版本与来源 | 准备 |
| --- | --- | --- |
| Emscripten | 7.0.1 | `EMSDK` 指向已激活的 SDK |
| Python | 3.10 以上，需提供 `tarfile.data_filter` | 建议使用 3.12 以上。构建脚本用 `python3 -I` 运行 |
| CMake | 3.22.1 以上（固定的 [glslang](https://github.com/KhronosGroup/glslang/blob/168d452a4f460d24b588fed08477a81c44ee27a1/CMakeLists.txt) 与 [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools/blob/b707790a898e44038547df54580022fc1cf89c3d/CMakeLists.txt) 要求） | 编译浏览器里的着色器编译器；已独立实测 3.31.6 |
| Ninja | 需有可用的 Ninja | 已独立实测 1.12.1 |
| Squirrel | 3.1（3.1 稳定版，文件日期 2016-03-27） | 源码放在 `squirrel-3.1/`，构建不下载；按原版改哈希表的初始大小（`run_entry_probe.squirrel_as_original`，第 22 篇第十三轮）之后，按 `tools/prepare_squirrel.py` 里固定的源码树哈希核对 |
| FreeType | 2.10.4，与原版 font_ft 相同 | `tools/prepare_freetype.py`，归档 SHA-256 固定 |
| GIFLIB | 6.1.3 | `tools/prepare_giflib.py`，归档 SHA-256 固定 |
| glslang、SPIRV-Tools、SPIRV-Headers、SPIRV-Cross | `tools/build_web_shaders.py` 里固定的提交 | 首次构建时按固定 SHA-256 取归档 |
| SDL3、libogg、libvorbis（Web） | Emscripten 的 port（SDL 3.4.2） | 随 SDK |
| SDL3（Linux 32 位） | 官方 SDL 3.4.16 开发头；Arch `lib32-sdl3-3.4.16-1` 运行库 | `tools/prepare_sdl3.py` 仅准备运行库；开发头另行从同版本官方发行包取得。可用 `python3 -I tools/check_sdl3_headers.py --include-root <包含 SDL3/ 的开发头目录>` 核对两项关键头及声明的版本；也可继续传单个 `SDL3/SDL_version.h`。 |

Squirrel 的清洁上游与项目准备后的源码是两个不同的验证层次。[官方 3.1 stable 具名归档](https://sourceforge.net/projects/squirrel/files/squirrel3/squirrel%203.1%20stable/) `squirrel_3_1_stable.tar.gz` 的公布 SHA-256 固定在 `tools/check_squirrel_upstream.py`，可用 `python3 -I tools/check_squirrel_upstream.py <archive>` 只读验证归档；它不会下载、解包或修改 vendor。现有 `tools/prepare_squirrel.py` 的准备后选定源码树摘要仍保留，两者不能互相替代。项目实际适配的完整差异和补丁身份仍需独立确认；必要的小修改应记录明确上游基准及独立补丁/提交，未证明差异前不替换当前依赖，也不将干净上游的独立构建当作当前项目的等价验证。 按现有公开选取规则对干净具名发行的 47 个文件计算，实际原始字节摘要为 `884b41156209622df608ad8958a27d63a645671dd7232f81ecfd340879dcf10d`，全部 CRLF 规范化为 LF 时为 `17d2d51d08597b401dc304b8fece56eabadd0c2f6c760f9834b7b217fe7bc889`；两者均不同于当前锁定的准备后摘要。这只证明上述两种干净源表示未复现下游摘要，不足以判断具体修改文件，仍需实际 vendor 和补丁对照。

Linux 的 [SDL 3.4.16 官方发行](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.16) 与 Web port 属于不同平台的依赖版本，不需要统一。Arch 发行包及其签名需按发行方的信任链验证；上述头文件检查不代替归档完整性或签名核对。该工具是独立的头文件检查，不是构建步骤。当前 native 构建入口尚未显式绑定该头根；独立检查也不能证明编译器实际 include 路径、链接库选择或运行时加载，不改变 Arch 软件包的签名验证状态。

这些源码默认在 `work/vendor/`；`TH175_VENDOR` 可指向别处，例如另一份工作树已经准备好的目录。

若着色器依赖报告源码树与固定归档不一致，请保留有差异的现有缓存，不要覆盖或删除；将 `TH175_VENDOR` 指向另一处干净的独立目录，仅为独立着色器工具按已声明的官方归档和原有校验重新准备。若工具发布失败且 `shader-tools.json` 缺失，不要把残留的 `.mjs`/`.wasm` 当作完整产物；确认许可证等前置条件后，按正常独立工具构建流程重试，不手工补造完成标记。

## 浏览器构建

```bash
EMSDK=/path/to/emsdk node tools/build-eagler.mjs
```

`tools/build_web_probe.py` 编出宿主 `th175.wasm` 和着色器编译器 `shader-compiler.wasm`，再组装 `build-eagler/`：

| 文件 | 作用 |
| --- | --- |
| `th175.html`、`eagler-shell.mjs`、`launcher-input.mjs` | 启动器里的页面、协议外壳和输入映射 |
| `th175.mjs`、`th175.wasm` | 宿主：Squirrel 3.1 执行原版字节码，SDL3 + WebGL 2 |
| `packages.mjs`、`package-worker.mjs` | 在 worker 里解密三个原版资源包 |
| `shader-runtime.mjs`、`shader-compiler.mjs`、`shader-compiler.wasm` | 把原版 HLSL 着色器在浏览器里翻译成 ESSL 3.00。这个编译器只支持浏览器，因为启动器打包时不接受 `node:` 导入；`tools/test_web_shaders.mjs` 用另外链接的 `shader-compiler-node` |
| `manifest.json`、`runtime-files.json` | 启动器读取的身份与文件清单（大小、SHA-256） |
| `licenses/` | 本作与第三方库的许可 |

在 eagler-touhou 里从仓库根目录构建：

```bash
npm run build:runtime -- --game=th175 --variant=normal --emsdk=/path/to/emsdk
EAGLER_DEVELOPMENT_GAMES=th175 npm start
```

第一条运行同一个 `tools/build-eagler.mjs`，并执行启动器的 Runtime 检查（文件集合、数据提供方式声明、协议外壳）；`--print-inputs` 列出编译输入与编译选项，供源码身份检查使用。

独立页面（选择原版文件、录像、原版着色器）：

```bash
python3 -I tools/build_web_probe.py --assets none --work work/web-standalone
python3 -I tools/serve_web_probe.py --work work/web-standalone --port 8176
```

## 启动器里的 Runtime

`web/eagler-shell.mjs` 实现 eagler-touhou 的 `eagler-touhou/1` 协议：

- **数据**：产品声明 `dataProvider: "original-files"`。启动器把玩家导入的 `data.cga`、`data.cgb`、`game.exe` 以同源地址交给 Runtime（`configure`/`resources`），它们保持为 Blob，启动时在 worker 里解密进 `/assets`，与独立页面相同。
- **启动**：`ready`（存档目录已挂载）→ `configure` → `launch` → `runtime-info` → `first-frame`（宿主画完第 1 帧）。之后每秒报告 `frame-health`、`audio-health`。
- **输入**：页面获得焦点时 SDL 直接读键盘；启动器持有焦点时转发的 `keyboard` 命令作为同样的键盘事件交给 SDL。
- **触摸**支持 th075 的格斗按键位图、摇杆和旧式按钮快照。独立页面使用自己的触屏控件，嵌入启动器时只使用父页面控件。详见[输入映射和接入说明](../notes/30-launcher-gate.md#启动器触摸输入2026-12-12)。
- **声音**：输出在音频线程上（AudioWorklet，`audio-health` 的后端报 `worklet`），浏览器没有 AudioWorklet 或采样率不是 48 kHz 时退回 SDL 的输出（`script`）。`ogg` 照常播放原版 BGM；`none` 只把 BGM 从输出里去掉，脚本看到的播放状态不变（`th175_mute_bgm`）。
- **存档**：`/savesth175` 下的 `save.dat`、`system.dat`，IndexedDB 持久化；`list`、`read`、`write`、`remove`、`sync` 只访问这两个文件。
- **退出**：`exit` 命令或游戏自己退出时暂停帧循环（`th175_pause`），写回存档，报告 `exit`。

`tools/test_web_eagler.mjs` 用同源父页面按协议启动游戏，通过转发的触控和键盘从标题进入角色选择，检查存档与退出。`tools/test_web_touch.mjs` 在独立页面模拟多指操作、旋转屏幕和取消触摸。

## 平台接入点

宿主的帧循环在 `tools/entry_probe.cpp`（浏览器是 `browser_frame`，顺序相同）：

1. **逻辑帧**：每个逻辑帧唤醒一次脚本主协程，即原版一次 `avs_pre_interactive`…`avs_post_interactive`。逻辑固定 60 Hz，与显示刷新率无关；脚本看到的时间是 1000000 + 帧号 × 1000 / 60。浏览器里每次刷新跑几个逻辑帧，按显示帧本身的时间（`requestAnimationFrame` 的时间戳）决定，不按回调开始的时间。
2. **输入**：唤醒之前采样 SDL 键盘与手柄（XInput、DirectInput 按原版 input.avs 的规则）；回放时读录像。
3. **呈现**：`composition.flush` 画上一逻辑帧排下的命令，然后提交。
4. **音频**：每帧推进所有声音并混 800 个采样（48 kHz 立体声 float）。桌面交给 SDL 音频流；网页有 AudioWorklet 时只把音效交给音频线程排队，BGM 由音频线程按自己的位置读主线程预先解码好的 PCM（`tools/probe_web_audio.hpp`、`web/audio-output.mjs`、`web/audio-worklet.mjs`，第 31 篇"声音输出移到 AudioWorklet"）。
5. **文件**：资源经挂载表读解密后的文件；存档在 `--user-data` 目录。

## 检查

```bash
node --test tools/test_launcher_input.mjs
node tools/test_audio_worklet.mjs
node tools/test_frame_clock.mjs
node tools/test_parsers.mjs
node tools/test_web_eagler.mjs --game /path/to/th175
node tools/test_web_touch.mjs --game /path/to/th175
node tools/test_web_probe.mjs --url http://127.0.0.1:8176/ --import-dir /path/to/th175 --story --tutorial
node tools/test_web_replay.mjs --game /path/to/th175 --replay 录像.rpy --complete
node tools/test_web_original_shaders.mjs --game /path/to/th175
```

前四项在 Node 里运行：`test_frame_clock.mjs` 用本机的 C++ 编译器，`test_parsers.mjs` 用 `work/vendor/emsdk` 的 em++（没有时用本机编译器），核对宿主自己实现的正则和数值解析与 C++ 库的结果相同。其余浏览器测试需要 `serve_web_probe.py` 在 8176 端口提供 `work/web-standalone`，以及 Playwright 和 Chromium（`--playwright`、`--browser`）。与原版逐帧对照的方法见 [PLAN.md](../PLAN.md) 和[第 30 篇](../notes/30-launcher-gate.md)。

### 近期独立普通回归（已实测）

以下不是完整测试列表。使用自写普通宿主 C++、Node 或 Python 夹具，不运行游戏、历史目标、原始资源或实际 SDK；模拟编译器及下载防线不表示真实编译器或网络已被执行。

| 范围 | 旧基线与实际失败 | 修复和结果 |
| --- | --- | --- |
| 帧计时 | [c8335de2](https://github.com/IAmNotGrass/th175/commit/c8335de28f6ebf8b17797258c4abb122a4e75493)：合成暂停例欠账 4000/5000 ms，恢复时补 4 tick；中间候选第 117 次恢复失锁。 | [291827fd](https://github.com/IAmNotGrass/th175/commit/291827fdb6347d656e4a7ab01663533fde725d40)：首帧欠账为 16.666667 ms、1 tick，300 次孤立恢复保持 `per_step=2`；GCC `-O0/-O2` 均输出 `FRAME_CLOCK_OK`。 |
| 启动器输入 | [291827fd](https://github.com/IAmNotGrass/th175/commit/291827fdb6347d656e4a7ab01663533fde725d40)：同一 14 项合成输入夹具 13/14，长距离抬指误发确认。 | [854a4bb9](https://github.com/IAmNotGrass/th175/commit/854a4bb9c8ee207274d000068acee5c3d54c2db6)：同一 14 项通过，非实际设备运行试验。 |
| SDL 独立开发头检查 | [1ad225dc](https://github.com/IAmNotGrass/th175/commit/1ad225dccf28b717064ef51ed8e0d899a13382e9)：原 6/6；隔离 CLI 报 `ModuleNotFoundError`，尚不识别 `--include-root`。 | [5f7b1448](https://github.com/IAmNotGrass/th175/commit/5f7b144827803b54a2086b767d1b61f0bcf64662)：自写头文件及 CLI 共 13/13；生产构建入口仍未绑定开发头根。 |
| FreeType 对象缓存 | [5f7b1448](https://github.com/IAmNotGrass/th175/commit/5f7b144827803b54a2086b767d1b61f0bcf64662)：原 12/12，但 6 个新模拟编译器测试存在失败；中间候选有 2 个配置路径别名失败。 | [6453bd9c](https://github.com/IAmNotGrass/th175/commit/6453bd9c2ee8dd385eda195d8c23dac969db0964)：对象缓存合成回归 18/18，原源码缓存 10/10。 |
| 独立着色器工具前置检查 | [6453bd9c](https://github.com/IAmNotGrass/th175/commit/6453bd9c2ee8dd385eda195d8c23dac969db0964)：4 项新前置错误夹具触发禁止联网的 mock；独立前置检查入口尚不存在。 | [cdacd857](https://github.com/IAmNotGrass/th175/commit/cdacd8575b9d461d909998056920a9d597a9d0ec)：5/5；未执行真实下载、构建或着色器转换。 |
| SDL / FreeType / GIFLIB 依赖缓存链接 | [2dbef389](https://github.com/IAmNotGrass/th175/commit/2dbef3897795f9ccfc83d1ddd6bb5a9c44870f2c)：三个独立合成夹具均错误接受两种不同的链接文本。 | [3193281f](https://github.com/IAmNotGrass/th175/commit/3193281fac1ed2fa10d28c643ab343ba6da7ec01)：SDL 10/10、FreeType 源码 11/11、GIFLIB 5/5，保留旧缓存及合成输入；新增链接文字夹具仅在 POSIX 平台验证。 |
| FreeType 对象缓存路径与内容 | [3193281f](https://github.com/IAmNotGrass/th175/commit/3193281fac1ed2fa10d28c643ab343ba6da7ec01)：一项合成改名与内容变化夹具未触发重编，共 22/23。 | [e2545e56](https://github.com/IAmNotGrass/th175/commit/e2545e565c41952fa0a5821a6f8d7d58ddb0487b)：改用结构化指纹及 schema 3；对象回归 23/23，另复跑源码缓存 11/11；未编译真实依赖。 |
| FreeType 对象缓存源码路径 | [ab43952f](https://github.com/IAmNotGrass/th175/commit/ab43952f320988bad286b904b9c77e2b07f4ca92)：三项新的相对或绝对路径合成夹具未触发重编；独立自写 C 源码的真实 GCC 编译亦复用了带旧源码路径的对象。 | [d0f9655d](https://github.com/IAmNotGrass/th175/commit/d0f9655d3a83bf441e000749517668efc3550fd6)：路径拼写与工作目录参与摘要，schema 4；对象 26/26、源码 11/11；同一独立 GCC 夹具确认对象包含新源码路径。未编译真实 FreeType。 |
| FreeType 对象缓存恢复 | [89ab887d](https://github.com/IAmNotGrass/th175/commit/89ab887d1919815509ece82604123c2ac212c025)：损坏 JSON 元数据令普通重试提前失败；新增合成链接用例未满足保留要求。 | [2f2e24ff](https://github.com/IAmNotGrass/th175/commit/2f2e24ff91b6e75bde4536b23d2b61b2f01a5585)：普通损坏记录按未命中重编，读取 I/O 错误仍报告，已有记录链接保留且不读取；对象 30/30、源码 11/11，均为自写夹具。 |
| 独立着色器工具构建目录 | [2f2e24ff](https://github.com/IAmNotGrass/th175/commit/2f2e24ff91b6e75bde4536b23d2b61b2f01a5585)：独立自写 C 静态库在同一 CMake 目录从自写工具链配置 A 切换 B 后（两包装器均转发同一宿主 GCC），生成命令和实际编译仍用 A。 | [266c6d33](https://github.com/IAmNotGrass/th175/commit/266c6d330cd5943a1f8b07654af5b5beae5916a8)：不同选定 SDK 路径使用各自 CMake 目录，保留旧缓存；同一自写库证明 B 使用 B，前置 7/7、发布 10/10、源码缓存 16/16；未构建真实 SDK 或着色器。 |

[普通辅助工具 CI](https://github.com/IAmNotGrass/th175/actions/runs/53196356135/job/164733171563) 已实际通过帧计时两种优化及输入 14/14、SDL 13/13、着色器前置 5/5；[独立依赖缓存 CI](https://github.com/IAmNotGrass/th175/actions/runs/53196082068) 已实际通过 SDL 缓存 9、FreeType 源码缓存 10、对象缓存 18、GIFLIB 缓存 4 项。表格记录各修复当次的本地验收；两条 CI 链接记录后续相应流水线的远端验收。结论仅适用于所列普通范围，不是完整项目运行验收或历史字节匹配进度。

上述两项更新后的[独立依赖缓存 CI](https://github.com/IAmNotGrass/th175/actions/runs/53199607712) 已实际通过四组，共 49 项普通合成测试；路径修复后的[远端同一流水线](https://github.com/IAmNotGrass/th175/actions/runs/53200341298) 四组同样全部通过，共 52 项；[缓存恢复更新后](https://github.com/IAmNotGrass/th175/actions/runs/53201627024) 四组再度全部通过，共 56 项。普通测试不增加历史覆盖。

[不同 SDK 路径修复后的普通辅助工具 CI](https://github.com/IAmNotGrass/th175/actions/runs/53202096844) 已实际通过帧计时、输入、独立 SDL 头检查及三组着色器工具普通回归。该结果不表示真实 SDK 或完整项目已构建。

### 普通工程尚待验收

以下是公开接口或静态审查发现的待验收边界，尚未完成生产接入或实际产品验证，不计入历史覆盖。

- 异步工具加载：无效初始化结果后的重新建立行为尚未独立验收。
- 图片预热调度：重复会话启停时的归属与旧会话取消边界尚未独立验收。
- 启动器触控取消：待确认实际接入分支后核对双方取消合同；目前未确认相应公开接入，也不声称线上故障或修复。
- Windows 普通测试入口：[Windows Server 2022 CI](https://github.com/IAmNotGrass/th175/actions/runs/53240283649) 已用 MSVC 19.29.30159、LINK 14.29.30159 与 SDK/UCRT 10.0.26100.0 在 /Od、/O2 两种优化配置下通过项目自有 FrameClock 的严格 x86 回归，产物均为 PE32、零警告；D3D/Windows 开发头的独立编译验收尚未完成，完整应用与历史环境仍未验证，本项不计历史字节匹配。
