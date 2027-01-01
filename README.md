# 東方剛欲異聞 · th175

東方剛欲異聞（Twilight Frontier / 上海アリス幻樂団，2021）的行为反编译移植：SDL3 + GLES 3 的宿主执行原版的 Squirrel 字节码，还原 AVS 引擎的原生部分，在 Linux 和浏览器（WebAssembly / WebGL 2）上运行。每一处行为都用原版逐帧对照来验证。

原版资源由玩家自己提供：浏览器在本机读取 `game.exe`、`data.cga`、`data.cgb`，仓库和构建产物里没有原版资源，也没有由它导出的内容。

[开发与构建](docs/DEVELOPMENT.md) · [启动器适配表](ADAPTATION.md) · [移植计划](PLAN.md) · [启动器验收](notes/30-launcher-gate.md) · [交接记录](HANDOFF.md)

## 与原版逐帧相同

原版不能录像，所以先做了录制器（`tools/recorder/`，[第 21 篇](notes/21-oracle-recorder.md)）：它在原版里记下脚本与原生函数之间的全部往来，固定加载、时钟、帧率、随机种子和输入。移植版回放同一份输入，输出同格式的记录逐条比较（[第 22 篇](notes/22-port-trace.md)），画面逐帧比较哈希（[第 28 篇](notes/28-frame-capture.md)）。

- **启动器验收通过**（2026-12-11）：7 个机体 × 故事、练习、挑战共 35 份未见的原版录像，在冻结的候选构建上一次全部通过，逻辑和画面都逐帧一致（[第 30 篇](notes/30-launcher-gate.md)）。
- 28 份回归录像（真人与自动游玩，覆盖 Easy 到 Hard、多个机体的通关）脚本记录逐条一致，浮点逐位相同。
- 浏览器里的逻辑与桌面逐字节相同；用录制器生成的原版着色器时，画面在这 35 份上也逐帧相同。

## 浏览器

```bash
python3 -I tools/build_web_probe.py --assets none --work work/web-standalone
python3 -I tools/serve_web_probe.py --work work/web-standalone --port 8176
```

打开 <http://127.0.0.1:8176/>，选择 `game.exe`、`data.cga`、`data.cgb`，点"打开标题"。可选：播放录像 mod 录的 `.rpy` 或 `.th175r`，导入录制器生成的原版着色器 `th175-shaders.json`。存档写入浏览器的 IndexedDB。

触屏设备进入游戏后会显示摇杆和四个按键。A 擦弹或确认，B 攻击或返回，按住 C 吸水，D 跳跃。横屏时控件在画面两侧，竖屏时在画面下方。点“收起按键”可切回键盘，点“触屏按键”可重新打开。回放时隐藏控件。

eagler-touhou 启动器里的版本是 `th175.html`（`web/eagler-shell.mjs`），构建见[开发与构建](docs/DEVELOPMENT.md)。

## 录像 mod

录制器同时是给玩家用的录像 mod：把 `th175rec.exe` 和 `th175rec.dll` 放到游戏目录，运行就录制，把 `.rpy` 或旧版 `.th175r` 拖到 exe 上就回放，不需要 Python 和 Steam 客户端。录像带游戏版本、起始存档和同步哈希，2 分 30 秒约 9 KB；回放可暂停、加速。移植版宿主和网页都能直接播放同一份录像，eagler-touhou 启动器的录像工作区还能拖动进度条跳转（[第 25 篇](notes/25-replay-mod.md)）。

```bash
python3 -I tools/build_recorder.py --dist
```

## Linux 宿主

```bash
python3 -I tools/run_entry_probe.py --title
python3 -I tools/run_entry_probe.py --play 录像.rpy
```

需要 32 位工具链、SDL3 3.4.16 的开发头及同版 32 位运行库，以及 `work/vendor` 下的 Squirrel 3.1、FreeType 2.10.4、GIFLIB（[开发与构建](docs/DEVELOPMENT.md)）。所有写入在 `work/`，不碰 Steam 安装目录里的存档。

## 分析笔记

- [资源包格式与解包](notes/02-package-format.md)、[原生 API 与入口](notes/03-native-api-and-entry.md)
- [SDL、目录与 CGS](notes/04-sdl-filesystem-and-cgs.md)、[CGS/GIF/图像](notes/05-cgs-and-image-runtime.md)
- [Shader](notes/06-pixelshader-runtime.md)、[字体](notes/07-text-runtime.md)、[存档](notes/08-save-runtime.md)
- [启动 shader 与遗漏模块](notes/09-startup-shaders-and-modules.md)、[动态波纹](notes/10-ripple-runtime.md)
- [Canvas 队列](notes/11-canvas-queue.md)、[图片绘制](notes/12-canvas-plot.md)、[字符偏移与目录游标](notes/13-character-offset-and-finder.md)
- [Linux 标题运行](notes/14-title-runtime.md)、[网页标题](notes/15-browser-title.md)
- [浏览器 shader 转换](notes/16-browser-shader-compiler.md)、[Sprite 与故事角色选择](notes/17-sprite-and-story-menu.md)
- [活动对象运行时与教程入口](notes/18-gameobject-runtime.md)、[教程地图](notes/19-tilemap-runtime.md)、[空间实体](notes/20-vspace-entity-runtime.md)
- [原版录制器与确定性对照](notes/21-oracle-recorder.md)、[移植版 trace 与原版逐条对照](notes/22-port-trace.md)
- [plang 剧情脚本 VM](notes/23-plang-vm.md)、[vspace 碰撞空间](notes/24-vspace.md)、[录像 mod](notes/25-replay-mod.md)
- [液体](notes/27-liquid.md)、[绘制对照](notes/28-frame-capture.md)、[内存](notes/29-memory.md)、[启动器验收](notes/30-launcher-gate.md)、[网页版流畅度](notes/31-browser-performance.md)

## 许可

移植代码以 [MIT 许可证](LICENSE)发布。构建里用到的第三方库（Squirrel、FreeType、GIFLIB、SDL3、libogg、libvorbis、glslang、SPIRV-Tools、SPIRV-Cross）的许可随构建产物放在 `licenses/`。
