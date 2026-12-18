# 30 · 启动器验收（eagler-touhou `docs/adaptation/reconstruction.md`）

2026-12-04。eagler-touhou 的 [reconstruction.md](https://github.com/Ritosa2333/eagler-touhou/blob/main/docs/adaptation/reconstruction.md) 规定进入启动器适配前的门槛：底层用 SDL3 + GLES 3；按原版列全验收项；每项用 5 份未见的原版 Replay 在冻结的候选构建上一次通过；原版与候选都从正常入口直接播放同一个原始 Replay，逻辑和画面逐帧一致。本篇记录这些要求在 th175 上怎么落实、做到哪里。

| 要求 | 状态 |
| --- | --- |
| SDL3 + GLES 3 | 已符合（第 06、15 篇，下面"底层登记"） |
| 列全验收项 | 已列（下面"验收项"） |
| 正常入口直接播放原始 Replay | 宿主 `run_entry_probe.py --play`、原版 `th175rec.exe` 都直接读 `.th175r`；网页版的页面能选录像文件播放（下面"直接播放"） |
| 逻辑逐帧一致 | 现有 28 份录像全部逐条一致（第 22 篇）；`--play` 直接播放 11 份 Windows 原版录像也逐条一致；35 份验收样本逐条一致 |
| 画面逐帧一致 | 13 份回归录像逐帧相同（第 28 篇第二十轮）；35 份验收样本逐帧相同（下面"验收结果"）；网页版在这 35 份上也逐帧相同（下面"网页的画面"） |
| 每项 5 份未见 Replay | 通过：35 份登记样本在冻结的候选 `fcc49e2` 上一次全部通过，逻辑和画面都逐帧一致（2026-12-11，下面"验收结果"）。这批样本已经用过 |

## 底层登记

| 项 | 桌面 | 网页 |
| --- | --- | --- |
| SDL | 3.4.16（Arch `lib32-sdl3-3.4.16`，32 位，`work/vendor/sdl3-32`，第 04 篇） | Emscripten 的 SDL3 port 3.4.2（`--use-port=sdl3`） |
| 渲染 API | SDL 的 GLES 2 渲染器（`opengles2`）上的 OpenGL ES 3.2 上下文，着色器 ESSL 3.20；本机 Mesa iris（Intel Arc） | WebGL 2（`-sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2`），请求 GLES 3.0，ESSL 3.00；有 DXVK 那份着色器时用它的 WebGL 2 版本（`th175_x`、`th175_fma`，下面"网页的画面"），没有时页面自己翻译 |
| 构建入口 | `python3 -I tools/run_entry_probe.py --mode sdl --build-only`：g++ `-m32 -O2 -msse2 -mfpmath=sse -ffp-contract=off`，Squirrel 3.1（`squirrel_as_original` 补丁）、FreeType 2.10.4、giflib 6.1.3；着色器运行前由 SPIRV-Cross 1.4.357 翻译（`probe_shaders.py`） | `tools/build_web_probe.py`（emsdk，`--use-port=sdl3 --use-port=vorbis`） |

接入点（`tools/entry_probe.cpp` 的帧循环，网页是 `browser_frame`，顺序相同）：

1. **逻辑帧**：每个渲染帧唤醒一次脚本主协程（`sq_wakeupvm`），即原版一次 `avs_pre_interactive`…`avs_post_interactive`。逻辑与显示频率无关：桌面窗口按 60 Hz 等待（`SDL_DelayNS`），隐藏窗口和 `--batch` 不等待，走的都是同一串帧；脚本看到的时间固定为 1000000 + 帧号 × 1000 / 60（第 21 篇的 clock）。
2. **输入采样**：唤醒之前 `update_input`：平时读 SDL 键盘、手柄（XInput、DirectInput 按原版 input.avs 的规则模拟，第 22 篇第二十轮）；回放时读录像的按键、精确按键读数、手柄状态和 DirectInput 结果（`probe_trace.hpp`）。
3. **呈现**：`composition.flush` 画上一逻辑帧排下的命令，`ProbeSDL::present`。第 r 个渲染帧画的是第 r − 1 逻辑帧的命令。
4. **音频**：每帧 `ProbeAudio::mix(800)`（48 kHz 立体声 float，800 帧 = 1/60 秒）交给 SDL 音频流（第 15 篇）。
5. **文件**：资源经挂载表读 `data.cga`/`data.cgb` 解出的文件（`run_entry_probe.py` 的 `mount_table`）；存档在 `--user-data`（`save.dat`、`system.dat`）；`--play` 时录像自带的起始存档写到 `<user-data>/playback/`，玩家自己的存档不读不写。

eagler-touhou `build.md` 里的 BUILD-01…06 已按那边的格式登记，见下面"接入启动器"。

## 验收项

原版没有道具或能力卡。按 reconstruction.md "机体和道具分别遍历"，列机体和与角色无关的系统选项：

| 类别 | 项 | 原版条件 |
| --- | --- | --- |
| 机体（7） | 灵梦、魔理沙、神奈子、村纱、依神姐妹、芙兰、饕餮 | 故事模式选人（`story_select.nut` 的 `charname_tbl`）；饕餮要先打出芙兰的 C 结局（`is_toutetsu_selectable = "flandreC" in ending_count`） |
| 难度（3） | Easy、Normal、Hard | 标题菜单选完 STORY MODE 后（`title.nut` 的 `update_menu1`：左右键让 `difficulty` 在 −1、0、1 之间循环，没有解锁条件）；`title/difficulty.png` 第四格的"??????"在这个版本里选不到 |
| 模式（3） | 故事、关卡练习、「強欲な挑戦」 | 练习在故事选关里；挑战要先用饕餮通关（第 22 篇第二十轮） |

标题菜单另有 MANUAL、MUSIC ROOM、CONFIG，不影响对局，不单列；它们的流程已在菜单截图组和 musicroom 录像里对照。`lib.screen.select_liquid_type` 是绘制用的液体样式，不是玩家选项（PLAN 原来把它列为选项，已更正）。

现有原版录像（全部已用过，只能做回归样本）覆盖：灵梦、魔理沙、神奈子、村纱、依神姐妹的 Easy 和 Normal，芙兰 Easy，饕餮故事（到第 8 关）和第 8 关练习。Hard 和挑战模式只有下面新录的样本。

**原版 Replay 是什么**：th175 原版不能存录像。这里的"原版 Replay"是录像 mod（第 25 篇）在原版上录的 `.th175r`：按键、手柄、窗口焦点、环境结果流、起始存档、vspace 实体边界，加每 60 帧一个同步哈希。这个定义已与 eagler-touhou 维护方说明。

## 直接播放

两边都从正常入口直接读同一个 `.th175r`，不再转换：

- **原版**：`th175rec.exe 录像.th175r`（Linux 下 `run_recorder.py --play`）。对照时另加 `--liquid-frame-sync`（autoplay 交来的录像都是开着它录的，不带液体结果流）和下面的 `--render-sync --frame-hashes`。
- **宿主**：`python3 -I tools/run_entry_probe.py --play 录像.th175r`（`--batch` 不弹窗口、不按 60 Hz 等待，`--trace`、`--frame-hashes` 照常可加）。`tools/probe_replay.hpp` 读录像：先核对 `game.exe`、`data.cga`、`data.cgb` 的大小和 SHA-256 与本机游戏目录一致（启动器在 Python 里核对，哈希按大小和修改时间缓存在 `work/game-hashes.json`），再按 th175rec.exe 回放时的规则送回按键（`KEYS`、`KRAW`）、手柄（`PADS`）、DirectInput（`DINP`）和结果流（`STRM`；液体结果流在录像里有就送回，没有就由宿主的求解器回答，与原版开 `--liquid-frame-sync` 时相同），起始存档写到 `<user-data>/playback/`，`VBND` 的实体边界交给 vspace（与 `--vspace-memory` 相同）。只有哈希没有内嵌存档的录像、固定规则少于 0x3F 的录像拒绝播放。宿主不核对 `SYNC`：同步哈希按原版原生函数的模块地址编号，宿主没有这张表；逻辑一致改由完整 trace 逐条比较。

- **网页**（2026-12-11）：页面在导入原版文件下面有"播放录像（可选）"，选一个 `.th175r`，按钮就从"打开标题"变成"播放录像"。播放前页面读录像的 `INFO`（帧数）和 `GAME`，像 th175rec.exe 那样核对 `game.exe`、`data.cga`、`data.cgb` 的大小和 SHA-256：选了原版文件的，在 worker 里按 8 MiB 一块算 SHA-256（`web/packages.mjs` 的 `Sha256`、`describeGameFiles`，不把 305 MB 的 data.cga 一次读进内存，三个文件约 5 秒）；用本机准备资源的构建，`build_web_probe.py` 在 `runtime-config.json` 里记下 `--game-dir` 里这三个文件的大小和哈希。不一致就在加载任何东西之前拒绝，说明是哪个文件，两个选择框仍可用、可以重选。核对通过后把录像写进浏览器的文件系统，以 `--play /replay.th175r` 代替 `--frames` 启动（播到录像的最后一帧）；宿主的其余检查（校验和、内嵌存档等）不通过时，页面显示宿主的 `REPLAY_ERROR`。起始存档写到 `/userdata/playback/`，不碰玩家自己的存档。播放中状态栏显示"正在播放录像 N / 总帧数"，播完显示"录像播放完毕"。

验证（`work/autoplay-in/play_all.sh`）：11 份 Windows 原版录像用 `--play` 直接播放，与各自的原版基准 trace 严格比较全部一致，条数与原来转换成按键脚本的回放相同（饕餮第 8 关 40,478,200 条……饕餮最远 184,098,488 条），包括不带 `VBND` 的芙兰 Easy。损坏的、版本不同的、内嵌存档被改的、只有存档哈希的录像都在启动前拒绝。

网页验证（2026-12-11，`work/web-play/run_all.sh`）：35 份验收样本逐份由 `run_web_oracle.mjs --play` 在无头 Chromium 里经页面的选择框播放（选三个原版文件和录像、点"播放录像"，带 trace），和桌面宿主 `--play --trace` 的 trace 逐字节比较，**35 份全部相同**（共 381,000 帧、8,795,817,458 字节；桌面宿主在验收里与原版逐条一致，所以网页版也与原版一致）。每份约 4 分钟（导入十几秒，之后按 60 Hz 播放），3 份同时跑共 62 分钟。`tools/test_web_replay.mjs` 检查页面本身：录像记的 data.cga 哈希改一个字节的被拒绝、游戏没有启动、选择框仍可用；改一个按键字节的报 "checksum mismatch (damaged file)"，状态栏不会被之后的刷新盖掉；正常的录像开始播放、状态栏显示进度。画面见下面"网页的画面"。

## 逐帧画面

### 原版的画面本来不逐帧确定

game.exe 的 `AVS::GameLoop`（构造 00417b80，`Run` 00418630）开两个线程：

- 逻辑线程（00417e30）按 60 Hz 的定时器（00419910）跑逻辑帧：到点就在定时器里把该跑的帧连着跑完（落后时一次跑好几帧），这期间一直拿着循环的互斥锁；然后如果上一趟绘制已经结束，就唤醒渲染线程。定时器读 `timeGetTime`（`AVS::Time` 的 +0xc，00417ad0）。
- 渲染线程（00418250）被唤醒后拿互斥锁调各模块的 `avs_pre_render`（composition 在这里取走已发布的画布），放开锁，再调 `avs_render`、`avs_post_render`；graphics_dx11 的另一个线程随后 Present。

所以渲染线程画的是最近一次发布的内容，逻辑线程可能已经领先好几帧，游戏线程直接改的纹理（dynamictexture 的波纹）比命令新，落后时还会整帧不画（第 28 篇"截图时机"）。原版自己两次运行的截图就可能不同。

### 渲染同步（录制器 `--render-sync`）

让原版每个逻辑帧恰好画一次、画完再走下一帧：逻辑帧 f 的 `avs_post_interactive` 之后，逻辑线程的 `timeGetTime` 停住，直到画 f 的那一趟 Present 返回。定时器看不到新的到点帧，逻辑循环照常反复放开互斥锁，渲染线程得以拿锁画这一趟。不能直接让逻辑线程等：它在帧里和轮询时间时都拿着互斥锁，等它就把渲染也卡住了（第一版这样做，每帧都等满超时）。

细节（`tools/recorder/recorder.c` 的 `render_sync_clock`、`logic_clock`）：

- 停住的时间不计入：逻辑时钟只按两次读之间的真实时间（乘 `--speed`）从上次给出的值往前走，停住时不走，所以放开后不会跳。
- 一帧的逻辑在跑时，时钟最多走到这一帧开始后 4 ms，帧开始那一次读不让时钟走：两帧之间每步不到 12 ms，帧开始时离它到点不到 12 ms，逻辑跑完时离到点不到 16 ms，下一帧（16.7 ms）还没到点，接着就被停住。原先是 17 ms，下一帧可以在慢的一帧（机器忙、抓绘制）的逻辑里到点：定时器在上一帧那一趟还没画完时就跑了下一帧（thread log 里的 `overtaken`），引擎只在渲染线程空闲时唤醒它，这一帧就没有人画，时钟停着等满 1 秒超时，帧哈希里缺这一帧（加奈子那一局抓绘制时 2,300 帧里缺第 60、1,749 帧，带 10 秒超时的一次缺了 156 帧）。改后同样的负载跑 12,000 帧没有一次超时，逐帧哈希和以前的基线全同。
- 两帧之间每次读最多走 12 ms：定时器靠轮询发现到点，步长小于一帧，越过一个到点时刻但不会越过两个，即使 `--speed 8`（真实的 2 ms 就是一整帧）唤醒晚了，或者定时器在落后太多时自己重置后要等好几帧。
- 两帧之间只有定时器自己那一次读让时钟走（`AVS::Time` 00417ad0 被 00419910 调用，`hk_TGT` 从 00417ad0 的栈帧看它返回到哪里），别的读给出原值，中间的真实时间留给定时器下一次读。定时器每次只读一次时钟，把到那时为止到点的帧连着跑完；外面的轮询循环（00417e30）在 `Sleep(1)` 之前还读一次时钟。原先这一次也让时钟走，两次定时器读之间就可能走两步（24 ms），定时器一次看到两帧到点，连着跑完：前一帧的那一趟开始时 `logic_ended` 已经是后一帧，帧哈希里前一帧缺、后一帧出现两次，第一个哈希是前一帧的画面（神奈子 Easy 第 38,896 帧，村纱 Easy 第 22,354、54,214 帧；宿主两帧都对）。两次读正好跨过毫秒边界才会这样，所以少：约每百万帧 3 次，机器忙时多（同时跑宿主时 24 万帧里 3 次）。录制器在每趟的帧号跳过一帧时把最近 2,048 个线程事件（`tr` 行：序号、帧、线程、事件、参数、毫秒、`logic_ended`、`pass_frame`）写进 recorder.log。抓到的三次都是逻辑线程在前一帧 `hold` 的同一个时钟值上开始了下一帧，结果看渲染线程当时走到哪里：神奈子 Easy 第 22,643 帧那一趟已经开始，但它的 Present 排在下一帧那一趟的 `avs_pre_render` 之后，两次 Present 都标成第 22,644 帧；第 83,693 帧那一趟标对了，第 83,694 帧没有自己的一趟，等满 5 秒超时；依神 Easy 第 30,428 帧那一趟还没开始，只画了第 30,429 帧。
- 两帧之间的时钟不超过下一帧到点后 4 ms。只让定时器的读走还不够：改后重录饕餮最远一份，第 47,606 帧仍然缺，两帧之间的时钟走了 24 ms，原因没有查清。所以录制器第一次看到 00419910 从 0x419994 读时钟时记下定时器对象（esi，它的 +0x24 是 `AVS::Time`），以后每次让时钟走都从对象算出下一帧的到点时刻（+0x08 起点、+0x10 已排、+0x50 间隔、+0x18 纳秒部分），时钟最多走到它后 4 ms（第 20 帧以后）。这样定时器每次读最多看到一帧到点；到点时刻早已过去时也只放一帧，一帧一帧追上，不会走到定时器自己的重置。录制器在每趟被抢跑（`frame overtaken`）时也写线程事件，事件里有定时器每次读到的值（`timer`）和那时的到点时刻（`due`）。改后 13 份回归基准全部重录（2026-12-10，共 986,995 帧），没有一次超时、跳帧或抢跑，饕餮最远那份的第 47,606 帧也在了；宿主与它们逐帧相同（第 28 篇第二十轮）。
- 画这一趟算"画完"要等 Present 返回，不是进入 Present：渲染线程在 Present 返回之后才把这一趟标为结束，逻辑线程只在上一趟结束时才唤醒渲染。曾经在进入 Present 时就放开，下一帧的逻辑偶尔赶在这之间结束，那一帧就没有人画，时钟又停着，只能等满 1 秒超时。
- 启动时的加载帧（第 1–10 帧渲染还没开始，第 12–16 帧是定时器加载后一次补跑的几帧）没有画面，原版任何一次运行都不画它们；之后每一帧都恰好画一次。
- 超时 5 秒（渲染开始前 0.1 秒），超时的帧记进 recorder.log。原来是 1 秒；定时器抢跑修好以后，超时只剩真慢的情况（六个宿主同时跑的时候，村纱 Easy 第 9,599 帧那一趟 1 秒内没开始），等久一点没有代价。那一帧的那一趟已经开始了就等到底（最多 30 秒）：抓绘制时每次 draw 都要读回，窗口被别的窗口挡住时 Present 也会卡很久（DXGI_STATUS_OCCLUDED，见过 20 秒）；这时放行，下一帧会在这一趟里跑掉，没有自己的那一趟。以前抓绘制时成对出现的漏帧（相隔约 25 帧）就是这样来的。连续几帧都要抓绘制时，上一帧抓完就为下一趟布置好（`frame_capture.h`），否则隔一帧抓一帧。

### 帧哈希

原版 `--frame-hashes`（要 `--render-sync`）在每次 Present 之前读回后备缓冲，写 `frame-hashes.txt`："<逻辑帧> <哈希>"，哈希是 MurmurHash3 x86_32 在种子 0 和 0x9747b28c 下对每个像素一个 u32（R | G << 8 | B << 16，忽略 alpha，逐行从上到下）的结果。读回用缓存的 staging 纹理和 16 字节的流式读取（SSE4.1 `MOVNTDQA`）：映射出来的显存是写合并的，逐字节读每帧要 150 ms，流式读取 5 ms。宿主 `--frame-hashes FILE` 在每个渲染帧 present 之前用同样的算法写同样的行（第 r 个渲染帧记为第 r − 1 逻辑帧）。`tools/frame_hashes.py compare 原版 宿主` 按逻辑帧比较，报告相同、不同、某一边缺的帧和第一处不同。

验证：

- 原版逐帧确定：饕餮第 8 关前 3,000 帧，1 倍速、8 倍速、带截图（截图附近降到 1 倍速）的几次运行，同一帧的哈希全部相同（2,980 帧），每帧恰好一次，没有超时。
- 两边的哈希算法一致：原版 `frame-000100.cap`、宿主 `frame-000101.png` 用 Python 按同一算法算出的值与各自 `frame-hashes` 里的相同。
- 速度：原版 8 倍速约 70 帧/秒（读回和哈希每帧约 15 ms）；宿主的读回改成异步（两个 pixel pack buffer 轮换，读这一帧、映射上一帧，`ProbeGL::hash_window_async`）之后约 170 帧/秒，原来同步读回约 35 帧/秒，两种读回的哈希逐帧相同。

第一份全程逐帧结果（`work/autoplay-in/frame_compare.sh`，饕餮第 8 关练习 22,948 帧）：原版画了第 11 帧和第 17–22,947 帧，共 22,932 帧，没有超时，同步检查 382/382；宿主 11,289 帧相同、11,643 帧不同，第一处不同是第 11 帧（第一帧画面）。不同的帧分成 1,593 段，多是短段，与以前截图统计里大量"零散 ±1"的那几类相符（第 28 篇末），要逐帧截图分类。比较工具把原版启动时没有画面的第 12–16 帧列为"原版缺"，这几帧原版任何一次运行都不画。

点采样的坐标截断改对之后（第 28 篇第十六轮），同一份录像 21,935 帧相同、997 帧不同，没有一帧变差；剩下的抽查全是 ±1 的零散像素，另有关卡标题的线段圆和第 14,614 帧的光柱两类。灵梦 Normal 全程（73,351 帧）：原版画了 73,329 帧（启动的 5 帧之外，有 6 帧因为同时在跑别的任务超时没画），宿主 71,903 帧相同（98.1%）、1,426 帧不同；神奈子 Normal 全程（81,819 帧）：原版画了 81,798 帧，宿主 80,044 帧相同（97.9%）、1,754 帧不同。

## 网页的画面

2026-12-11。浏览器的帧循环（`browser_frame`）也写 `--frame-hashes`：每个 tick 画完、提交之前用 `SDL_RenderReadPixels` 读回（WebGL 提交后不保留绘图缓冲），算法和编号与桌面相同（第 r 个渲染帧记为第 r − 1 逻辑帧）；`--capture-frames`、`--capture-dir` 在浏览器里也能用。`run_web_oracle.mjs` 加了 `--frame-hashes`、`--capture-frames`/`--capture-dir`（从浏览器的文件系统取回）和 `--shaders`（见下）。

页面自己翻译的着色器（浏览器里 glslang → SPIRV-Cross ESSL 3.00）：`marisa-practice` 原版画的 8,983 帧里只有 4,622 帧相同。桌面逐帧相同靠的是 DXVK 为原版生成的那份着色器（第 28 篇第二十轮），它的 `precise` 照 DXVK 的语义加满，fxc 的 mad 是 `fma`。WebGL 2 的 ESSL 3.00 两样都没有，做法如下：

- `dxvk_shaders.py build` 给每份着色器多写一个 `.webgl.frag`，并把它们打包成 `th175-shaders.json`（见下）。SPIRV-Cross 加 `--force-temporary`，每个 SPIR-V 结果单独一条语句。每个 float 临时值都套 `th175_x`：与一个宿主从不设置、所以为 0 的 uniform `th175_zero` 做整数异或。编译器看不穿这一步，也就不能把它和用到它的运算融合或改写，作用相当于单个运算上的 `precise`。`fma` 换成 `th175_fma`。桌面用的 `.dxvk.frag` 一字不变：44 份都与改动前的工具生成的逐字相同。
- `th175_fma`（`tools/probe_gl_exact.hpp`）用整数按位算 a·b + c，只舍入一次。乘积用 12 位分段算出 48 位，加数对齐时移出的位记为粘滞位，规格化后就近取偶。非规格化的输入和结果冲成带符号的 0；Inf/NaN、零或非规格化的操作数走普通运算，那里两者结果相同。它写成没有分支的直线代码。第一版带分支和提前返回，内联几十次后，驱动编译最慢的 bloom 着色器（57 次 fma）要 9.9 秒，网页开头在第 1 帧停一分多钟；直线代码只要 1.9 秒。播 120 帧的整段用时从 21.3 秒变为 27.1 秒（含导入），也就是开头多出约 6 秒。
- 核对用 `tools/test_gl_exact.cpp`，跑在本机 Mesa 的无表面 EGL 上下文（GLES 3.2）上。六组共 629 万组操作数：任意位、指数相近、几乎抵消、结果靠近下溢、结果靠近上溢、短尾数。GPU 自己的 `precise fma` 与 C 库的 `fmaf`（输入和结果冲零）逐位相同，`th175_fma` 与 GPU 的逐位相同。同一检查还表明，本机 Mesa 对不带 `precise` 的 `a*b+c` 并没有融合，结果就是先舍入乘积；所以 `th175_x` 在本机不是必需的，是给别的驱动和 ANGLE 后端的保证。44 份 `.webgl.frag` 全部按 ESSL 3.00 编译通过（同一工具加文件参数）。
- 页面自己翻译的着色器里的 `sin`/`cos`（第 28 篇第十五轮的 `th175_sincos`）在网页上也改用 `th175_x` 和 `th175_fma`，运算与桌面的 `precise`、`fma` 版本相同。`marisa-practice` 因此从 4,622 帧变为 4,628 帧相同。剩下的差别来自 glslang 与 fxc 的编译方式，与桌面改用 DXVK 那份之前一样。

和桌面一样，DXVK 那份着色器由玩家自己的游戏经录制器生成，只放在 `work/`。页面用它的方式如下：

- `dxvk_shaders.py build` 写 `work/dxvk-shaders/th175-shaders.json`（`th175/dxvk-shaders-webgl/1`，44 个着色器，175 KB）。每个着色器带四样东西：宿主着色器表的键（路径哈希、入口、profile）、`.fx` 的路径、生成它的那份 `.fx` 原文的 SHA-256（按解包出来的文件算）、WebGL 2 源码。`run_entry_probe.py` 自动重建 DXVK 着色器时，这个文件也随之更新。原来的 `cache.webgl.tsv` 不再写。
- 页面在导入原版文件下面加了"原版着色器（可选）"。点开始后，页面先读这个文件、核对格式，再让 worker 读三个资源包的索引，只解出包里列出的这几个 `.fx` 算 SHA-256（`web/packages.mjs` 的 `shaderSourceProblem`）。有一个缺少或不同，就在加载任何东西之前拒绝，说明是哪个文件，选择框仍可用。用本机准备资源的构建在导入后用文件系统里的同样文件核对。
- 核对通过后，着色器写到 `/original-shaders/`，另加一个 `--shader-map /original-shaders.tsv`，它的行盖过页面自己的翻译；不在其中的着色器仍由页面翻译。状态栏后面加"（原版着色器 44 个）"。
- `run_web_oracle.mjs --shaders th175-shaders.json` 像玩家一样在这个选择框里选。`tools/test_web_original_shaders.mjs` 检查三种情况：第一个着色器的原文哈希改一位的被拒绝（"…data/cutin/shader/bg_blend.fx 与生成着色器时的不同"），游戏没有启动、选择框仍可用；别的 JSON 被拒绝；正常的文件被采用：映射 44 行，页面自己翻译 0 个，标题画面运行到 600 帧，没有着色器错误。正常的文件能通过核对，也说明页面在浏览器里解出的 `.fx` 与生成时用的逐字节相同。

结果（`work/web-pic/run_all.sh`；无头 Chromium，`--enable-gpu`，Intel Arc / Mesa 26.3）：35 份验收样本经页面的选录像播放，用这份着色器（这一批还没有选择框，由测试工具直接写进浏览器的文件系统），把逐帧哈希与验收时桌面宿主的比较。桌面宿主的哈希存在 `work/gate/run-fcc49e2/*.port-hashes.txt`，在原版画的每一帧上都与原版相同。**35 份全部逐帧相同**：从第 1 帧到最后共 380,965 帧，原版画的 380,453 帧都在其中，所以网页的画面在这些帧上与原版相同。每份约 7–11 分钟（带读回，3 份同时跑时每份约 17–19 帧/秒），共 1 小时 57 分。这一批用的是带分支的第一版 `th175_fma`；改成直线代码后，`marisa-practice` 重跑 8,999 帧仍全部相同，两版在上面的 629 万组操作数上也都与 GPU 逐位相同。有了选择框之后，又经页面选 `th175-shaders.json` 跑了故事、练习、挑战各一份（`work/web-pic/page_bundle.sh`：`toutetu-story-normal`、`marisa-practice`、`kanako-challenge`），共 29,997 帧，全部与桌面宿主相同。

## 样本

**怎么录**（与 autoplay 分支交来的 Windows 原版录像同一条路）：`tools/gate_record.py` 对每份计划中的样本，先在宿主上跑 `tools/autoplay/gate_route.nut`（标题 → STORY MODE → 指定难度 → 指定角色 → 故事开头、某一关练习或挑战，之后沿用 `story_route.nut` 的打法，按样本种子改节奏；只读游戏状态，不调 `rand`）得到按键脚本和起始存档（`run_entry_probe.py --autoplay --record`，起始存档是全解锁的 `work/play-saves`），再让原版按这份按键跑一遍，由录制器写出原版录像（`run_recorder.py --input --liquid-frame-sync --speed 8`）。录的过程不做任何比较，样本保持未见。

**录像里不再带液体结果**：录制器在 `--liquid-frame-sync` 下不再记录液体查询的结果（液体在固定调度下本来就可复现），并在录像 INFO 里设 `RF_LIQUID_SYNC`（0x10）；回放带这个标志的录像时自动打开固定调度。于是原版的正常入口就是 `th175rec.exe 录像.th175r`，不用再加参数，也不用 `replay_without_liquid.py` 去掉结果流。验证（一份不登记的试录，6,000 帧）：原版不加参数回放时自动打开固定调度，100/100 个同步检查通过；宿主 `--play` 与它 5,624,165 条逐条一致。

**计划**（35 份，每份覆盖一个机体、一个难度、一个模式）：每个机体 3 份故事（Easy、Normal、Hard）、1 份关卡练习、1 份挑战；芙兰在这份存档里没有开放的练习关，换成第 4 份故事。合计：每个机体 5 份；Easy 12、Normal 13、Hard 10；故事 22、练习 6、挑战 7。故事样本 12,000 帧，练习和挑战 9,000 帧。登记表 `work/gate/registry.json`（每份的文件、SHA-256、帧数、覆盖的项、录制时间、此前使用：无），录像本身在 `work/gate/samples/`。

2026-12-06 录完 35 份（每份约 90 秒），都到了计划中的难度、角色和关卡（宿主上 agent 的记录，没有一份被挡住），录像都带 `RF_LIQUID_SYNC`、不带液体结果、带 vspace 边界。登记顺序即验收顺序：

| # | 样本 | 机体 | 难度 | 模式 | 帧数 | 字节 | SHA-256 |
| ---: | --- | --- | --- | --- | ---: | ---: | --- |
| 1 | `reimu-story-easy` | reimu | Easy | 故事 | 12,000 | 10,090 | `cab898d8a18632de5f1d04662f2af5d46fc51afcf2e56965fb42e62d1704c960` |
| 2 | `reimu-story-normal` | reimu | Normal | 故事 | 12,000 | 10,527 | `42a056f97885b6f7c4b63904a2c87a2c6e898e5eaee9b9d6d6345f3164c8f3d7` |
| 3 | `reimu-story-hard` | reimu | Hard | 故事 | 12,000 | 10,437 | `d6a06a9b94033a2da4d5f2760d5a5bae9329bfecd8eab54a3b81f15be9d4fdec` |
| 4 | `reimu-practice` | reimu | Easy | 练习 | 9,000 | 25,789 | `78f88e7ee91555aebc6444364a28a88eaa7f2a3507a267e948c744a1cb85e595` |
| 5 | `reimu-challenge` | reimu | Normal | 挑战 | 9,000 | 25,351 | `0341fb002530bcf5799a5f6ffa9515eba3c0c65da71c950af333281c1295e2e4` |
| 6 | `marisa-story-easy` | marisa | Easy | 故事 | 12,000 | 16,370 | `d88c7fa889aeca192fa154dfedc6b3626efd16ab837d1eb981dce6855be0a806` |
| 7 | `marisa-story-normal` | marisa | Normal | 故事 | 12,000 | 16,137 | `fa5c8848b68d2ad553eec4474ba80fc40b3367482fc855c3a014a8e1510e03f2` |
| 8 | `marisa-story-hard` | marisa | Hard | 故事 | 12,000 | 15,678 | `2b32340511ae91bd7ca703cd8ca6e9c0547204be8ad2aa57b27c1d8b93f2bf0e` |
| 9 | `marisa-practice` | marisa | Normal | 练习 | 9,000 | 47,739 | `944e065b63b9b97126aedfe2280ce6feb90f00f8f40d11d02495df63d5cb9a57` |
| 10 | `marisa-challenge` | marisa | Hard | 挑战 | 9,000 | 31,261 | `d95fdb44a7a3d09be4e33ddf0e9a9d70c9b3622337922477b8b857e43e576a5f` |
| 11 | `kanako-story-easy` | kanako | Easy | 故事 | 12,000 | 14,315 | `26f79c6a9583157ca46ce0448580fc97f5eb9310fb7156d96ea664af066c1779` |
| 12 | `kanako-story-normal` | kanako | Normal | 故事 | 12,000 | 14,401 | `7d4a6f9cd2ad9433f34c86c8bf24a54c8b0077bb08f8f4cae56dc7f0a454fd34` |
| 13 | `kanako-story-hard` | kanako | Hard | 故事 | 12,000 | 14,542 | `9c1a0667005071e962157cbcf85d7cce2e8ee1dfcc0fbad7d91a32bbf5caabb2` |
| 14 | `kanako-practice` | kanako | Hard | 练习 | 9,000 | 22,061 | `2ed57d3537b35873c7056e4c7a1051ad9ad4a334e2953b3df7774f83b66b6cb2` |
| 15 | `kanako-challenge` | kanako | Easy | 挑战 | 9,000 | 10,586 | `cfad0b2bcb3711c328365a5f0bcbb5b47cb633b1813acd95c23eee819f08f160` |
| 16 | `murasa-story-easy` | murasa | Easy | 故事 | 12,000 | 11,323 | `81f44ed4a5cfce1fef9370c8b7725de2e6273f4070af596abc8f43d91d9a75ea` |
| 17 | `murasa-story-normal` | murasa | Normal | 故事 | 12,000 | 11,360 | `971506e3b998a26b7fec77750bc89a992b8126dd490fa877cf978bbb97f0f3d2` |
| 18 | `murasa-story-hard` | murasa | Hard | 故事 | 12,000 | 11,470 | `8c41f27baedf7713f2412680be011c658e02acb9454616a40ce5549c5fd6d914` |
| 19 | `murasa-practice` | murasa | Easy | 练习 | 9,000 | 13,548 | `6e03a7e8cf0b80b5fc2363de8ac53aa6c3084ed73d14e5f592cf61e002995a6b` |
| 20 | `murasa-challenge` | murasa | Normal | 挑战 | 9,000 | 20,059 | `866f7c2dabc877fbfb39b49fd5e176443bbf4e892cf81a82781a0bd29fcb6d63` |
| 21 | `yorigami_js-story-easy` | yorigami_js | Easy | 故事 | 12,000 | 9,689 | `31b2b5d2d800e8487e7bcf8ca134d54f04ae63361969dde84cec28acf671291e` |
| 22 | `yorigami_js-story-normal` | yorigami_js | Normal | 故事 | 12,000 | 9,806 | `c4edc096bd8b95fb9e9d0e11dc35e84de8063111ebe169a71e4a919a3bbdb839` |
| 23 | `yorigami_js-story-hard` | yorigami_js | Hard | 故事 | 12,000 | 9,522 | `8976bc2dd480ba60585915d06bff53b4cf1dc7b93a9e7fab944f905334ffb7f9` |
| 24 | `yorigami_js-practice` | yorigami_js | Normal | 练习 | 9,000 | 20,548 | `b206a04d8c0c7b06a8e3314bcd8ebbc007e839d1c212d7c8399ac7858908d25d` |
| 25 | `yorigami_js-challenge` | yorigami_js | Hard | 挑战 | 9,000 | 18,631 | `a3fa5309c73591fa98c319160c2de2502b69752203c5726939b54f0606e89029` |
| 26 | `flandre-story-easy` | flandre | Easy | 故事 | 12,000 | 21,279 | `16ff19e7c6795bcc6d8e77a97a7d971f64ced3dfe0cf4689505be614c17cf30d` |
| 27 | `flandre-story-normal` | flandre | Normal | 故事 | 12,000 | 23,220 | `c160f3f54700f419a80245743939684fa9f76389f2c61fe6154f241b40256c65` |
| 28 | `flandre-story-hard` | flandre | Hard | 故事 | 12,000 | 22,648 | `d66a6509e93798ab22d928e9a099886620e0d1531df8e7572485d52ac48be605` |
| 29 | `flandre-story-normal-2` | flandre | Normal | 故事 | 12,000 | 22,870 | `77c9bcc9dbf91066ea6950ee954769aea73a1eeb5cf688813d5281d4d718a618` |
| 30 | `flandre-challenge` | flandre | Easy | 挑战 | 9,000 | 25,163 | `ab89bcbd98331caabd57d0a3751c1f688db15300c710f60d5bbcc6c05b77fe43` |
| 31 | `toutetu-story-easy` | toutetu | Easy | 故事 | 12,000 | 9,671 | `fa511df172a28e79e1ba9fff2e461a772102ed478d8d07bd6e9ed734d59b9ec3` |
| 32 | `toutetu-story-normal` | toutetu | Normal | 故事 | 12,000 | 9,755 | `35fa0adfd3ab5f021e3df474e5b41ef2ba35414b68e6a9c6ab0913e95371ffa8` |
| 33 | `toutetu-story-hard` | toutetu | Hard | 故事 | 12,000 | 9,832 | `e0cdc930356d7968843a341c7532fdf74cac41453671435551d71fdceccbec73` |
| 34 | `toutetu-practice` | toutetu | Easy | 练习 | 9,000 | 21,906 | `87e55d339c43a065938d2d299e9bb9ba17c5c32a30b57ea6f7ed80170e1a9f31` |
| 35 | `toutetu-challenge` | toutetu | Normal | 挑战 | 9,000 | 18,847 | `151a97f960905cfc1fe7000486b29023128089a9f4c5a8834bf66cc142be9022` |

**验收怎么跑**：`tools/gate_run.py 登记表 输出目录`。先冻结候选（提交 SHA，未提交的改动就拒绝；宿主二进制、录制器的 SHA-256），再按登记顺序逐份：核对样本哈希；原版 `--play --render-sync --frame-hashes`（带完整 trace）；宿主 `--play --trace --frame-hashes`；trace 逐条比较、画面逐帧比较；每份写一份报告（比较的条数和帧数、逻辑和画面的结论、第一处偏离），最后写 summary.json（是否全部通过、每项是否够 5 份）。原版启动时不画的帧（第 1–10、12–16 帧）列出不判失败；之后原版漏画的帧（渲染同步超时）判失败。

`gate_run.py` 在一份不登记的试录上试跑过（6,000 帧，约 4 分钟）：逻辑 5,624,165 条一致、同步 100/100；画面 5,983 帧里 5,532 帧相同，第一处是第 11 帧，所以这一份不通过——和回归样本的情况一样。

当时没有跑这批样本：画面还有 ±1 的帧（第 28 篇第十六轮），按 reconstruction.md，一轮里任一份不通过，这批样本就转为回归样本，要重新录一批。先用回归样本把画面修到逐帧相同（第 28 篇第二十轮，13 份），再冻结候选、跑这一批（下面"验收结果"）。

## 验收结果

2026-12-11，候选是提交 `fcc49e2`（工作区干净），宿主 `work/entry-probe/entry_probe-sdl` SHA-256 `ff8814005c75cbde9973aa1eae8d1a4072382aa4ca4e0af6ce38296546333c68`，录制器 `th175rec.exe` `ec162ec76bffcd6759222bfb85d8815f0748e2b024561888c6dbe13d7ffc9ad0`、`th175rec.dll` `937c882549e923a3e29c683a55ecfd1a4983a1eaca5cf56609082d280f0f842d`，登记表 SHA-256 `b121f8236e756b258020a2ce4562fb36efdd96e2fcad3cc0e99d65b258d1aa3e`（`work/gate/run-fcc49e2/candidate.json`）。`gate_run.py work/gate/registry.json work/gate/run-fcc49e2` 按登记顺序跑完 35 份，用时 4 小时 40 分（每份 6–10 分钟），**35 份全部通过**，summary.json `passed: true`，每个机体、难度、模式都至少 5 份（每个机体 5，Easy 12、Normal 13、Hard 10，故事 22、练习 6、挑战 7）。

合计：脚本记录 454,455,580 条逐条一致；原版画的 380,453 帧逐帧相同，宿主没有缺帧；原版的同步检查 6,350 个全部通过，渲染同步没有一次超时，启动以后没有漏画或画两次的帧。原版启动时不画的是第 1–10、12–15 帧（有的到 16），按规则列出不判失败。

| # | 样本 | 脚本记录（逐条一致） | 原版同步检查 | 画面相同 / 原版画的帧 | 启动不画的帧 | 结论 |
| ---: | --- | ---: | ---: | ---: | ---: | --- |
| 1 | `reimu-story-easy` | 13,587,283 | 200/200 | 11,985 / 11,985 | 14 | 通过 |
| 2 | `reimu-story-normal` | 13,602,401 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 3 | `reimu-story-hard` | 13,587,283 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 4 | `reimu-practice` | 12,145,356 | 150/150 | 8,984 / 8,984 | 15 | 通过 |
| 5 | `reimu-challenge` | 12,770,387 | 150/150 | 8,984 / 8,984 | 15 | 通过 |
| 6 | `marisa-story-easy` | 12,425,514 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 7 | `marisa-story-normal` | 12,436,961 | 200/200 | 11,985 / 11,985 | 14 | 通过 |
| 8 | `marisa-story-hard` | 12,425,514 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 9 | `marisa-practice` | 14,248,683 | 150/150 | 8,984 / 8,984 | 15 | 通过 |
| 10 | `marisa-challenge` | 11,890,930 | 150/150 | 8,984 / 8,984 | 15 | 通过 |
| 11 | `kanako-story-easy` | 13,228,238 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 12 | `kanako-story-normal` | 13,241,875 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 13 | `kanako-story-hard` | 13,228,238 | 200/200 | 11,985 / 11,985 | 14 | 通过 |
| 14 | `kanako-practice` | 10,351,271 | 150/150 | 8,984 / 8,984 | 15 | 通过 |
| 15 | `kanako-challenge` | 7,994,246 | 150/150 | 8,985 / 8,985 | 14 | 通过 |
| 16 | `murasa-story-easy` | 10,531,030 | 200/200 | 11,985 / 11,985 | 14 | 通过 |
| 17 | `murasa-story-normal` | 10,538,456 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 18 | `murasa-story-hard` | 10,531,030 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 19 | `murasa-practice` | 9,049,437 | 150/150 | 8,984 / 8,984 | 15 | 通过 |
| 20 | `murasa-challenge` | 11,653,398 | 150/150 | 8,984 / 8,984 | 15 | 通过 |
| 21 | `yorigami_js-story-easy` | 15,164,541 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 22 | `yorigami_js-story-normal` | 15,182,255 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 23 | `yorigami_js-story-hard` | 15,164,541 | 200/200 | 11,985 / 11,985 | 14 | 通过 |
| 24 | `yorigami_js-practice` | 19,099,446 | 150/150 | 8,984 / 8,984 | 15 | 通过 |
| 25 | `yorigami_js-challenge` | 11,748,017 | 150/150 | 8,985 / 8,985 | 14 | 通过 |
| 26 | `flandre-story-easy` | 19,492,712 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 27 | `flandre-story-normal` | 19,044,583 | 200/200 | 11,985 / 11,985 | 14 | 通过 |
| 28 | `flandre-story-hard` | 19,015,407 | 200/200 | 11,985 / 11,985 | 14 | 通过 |
| 29 | `flandre-story-normal-2` | 19,044,583 | 200/200 | 11,985 / 11,985 | 14 | 通过 |
| 30 | `flandre-challenge` | 10,768,392 | 150/150 | 8,984 / 8,984 | 15 | 通过 |
| 31 | `toutetu-story-easy` | 10,284,661 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 32 | `toutetu-story-normal` | 10,291,776 | 200/200 | 11,984 / 11,984 | 15 | 通过 |
| 33 | `toutetu-story-hard` | 10,284,661 | 200/200 | 11,985 / 11,985 | 14 | 通过 |
| 34 | `toutetu-practice` | 9,115,468 | 150/150 | 8,985 / 8,985 | 14 | 通过 |
| 35 | `toutetu-challenge` | 11,287,006 | 150/150 | 8,985 / 8,985 | 14 | 通过 |

按 reconstruction.md，这批样本已经用过，之后只能当回归样本；再做一轮验收要重新录一批未见的样本。

## 接入启动器

2026-12-11，eagler-touhou 的分支 `feat/th175`（从上游 `main` 的 `49f4b1e` 开出）用 `git subtree add --prefix=ports/th175` 接入本仓库，来源登记在那边的 `docs/migration/th175-subtree-20261211.md`。

- **作品登记**：`testOnly`、`importOnly`，数据提供方式 `original-files`，资源走 `resources` 命令。
  - 玩家在安装窗口选自己的 `data.cga`、`data.cgb`、`game.exe`。导入时只检查文件大小上限，以及 `game.exe` 是否以 `MZ` 开头；包的索引由 Runtime 自己读取和核对。
  - 音乐声明为 `embeddedOgg`（BGM 在 `data.cga` 里），存档根目录 `/savesth175`。
- **构建**：配方是 `runtime-builds.json` 的 node 构建，入口是 `tools/build-eagler.mjs`。依赖源码由 `TH175_VENDOR` 指定，产出 21 个文件，启动器自带的 Runtime 检查（文件名、功能声明、数据外壳、协议源码）全部通过。
- **开发服务器**：用 `EAGLER_DEVELOPMENT_GAMES=th175` 启动，脚本按真实页面操作。
  - 导入用 5 秒，约 23 秒出首帧，第 1,800 帧到标题。
  - 启动器转发的 Z 键能从标题进入角色选择。
  - "退出游戏"会先 `sync` 再返回；文件管理里列出 `save.dat` 和 `system.dat`。
- **真实启动器才发现的问题**（协议模拟页面没有暴露）：
  - 启动器每次启动都会发触摸层状态，外壳原先把它当错误，游戏停在首帧。
  - 画布铺满了 iframe，SDL 按 iframe 的比例分配绘制缓冲，画面被拉伸。现在画布框固定为 16:9。
  - 协议要求的 `transfer` 事件之前没有发，现在解包原版文件时报告进度。
  - 依赖源码在仓库外时，网页构建给源码命名会出错。
- **适配表**：在那边的 `ports/th175/ADAPTATION.md`。BUILD-01～06 已验证，记录在 `archive/th175-integration-20261211/`。另有 5 项共享检查没过：触摸映射、手柄接口、画面呈现、即时音效（见 PLAN 的 G）。

## 启动器触摸输入（2026-12-12）

`web/launcher-input.mjs` 按[启动器输入协议](https://github.com/Ritosa2333/eagler-touhou/blob/72b298e673926eab9b14f0e10001e828ac5d1034/launcher/docs/GAME_ADAPTER_CONTRACT.md)处理快照和触点，经 `web/eagler-shell.mjs` 送到 SDL 的键盘输入路径。按键位图参考 [th075 的产品声明](https://github.com/Ritosa2333/eagler-touhou/blob/72b298e673926eab9b14f0e10001e828ac5d1034/common/contracts/product-catalog.mjs#L371-L382)和[运行时](https://github.com/Ritosa2333/eagler-touhou/blob/72b298e673926eab9b14f0e10001e828ac5d1034/ports/th075/web/sdl-runtime/shell.mjs#L72-L94)。

在启动器登记 th175 时使用 `inputProfile: "fighting"` 和 `touchMovementModes: ["joystick","joystick-free"]`。按下和松开都发送完整的 `actionButtons` 位图，多个键的值按位或。值为零表示全部松开。D 用 th175 的上方向和 Z 实现跳跃快捷键。配置与适配表在启动器仓库，本仓库只提供接收端及独立页面。

| 操作 | 游戏输入 |
| --- | --- |
| 摇杆、单指拖动 | 八方向，摇杆径向死区 20%。直接拖动优先，松手恢复摇杆，灵敏度 100～300 只影响拖动距离 |
| A / fire，位值 1 | Z，确认或擦弹 |
| B / focus，位值 2 | X，攻击或返回 |
| C / bomb，位值 4 | C，按住吸水，松开释放 |
| D / function，位值 8 | ↑ + Z，跳跃 |
| 单指轻点、第二指按住 | 轻点确认，第二指按住 C |
| 退出按钮的 escapeSerial | Esc |

快照可放在消息顶层或 `controls` 下。只有省略位图时才按旧协议把慢速、射击和炸弹分别映射到 Z、X 和短按 C。同源启动器可通过 `__eaglerDirectInputBridge` 同步投递无需应答的输入，普通消息沿用 `postMessage`。

转发键盘和触摸分别记录按住的键，最后一个来源松开才发送抬键。取消触摸保留转发键盘，失焦、页面隐藏和退出清空全部输入。相同的炸弹和退出序号不重复触发。从浏览器前进后退缓存返回时恢复游戏帧循环。

本地用 `node --test tools/test_launcher_input.mjs` 验证状态转换。`tools/test_web_eagler.mjs` 在 Chrome 模拟同源启动器，加载本机原版文件，检查方向键交接、拖动、确认、30 次按下和松开对应的 60 个键盘事件、页面暂停与恢复、存档限制及退出。事件数只验证传输层。独立网页的 `tools/test_web_touch.mjs` 在 Chromium 模拟横竖屏、三指斜移加攻击和吸水、取消操作与进入选人。真机和外部启动器的控件布局仍待验收。

## 共享检查（2026-12-17）

接入时没过的 5 项共享检查都改了，`ports:check --game=th175` 从 5/10 到 10/10（见下面的"结果"）。启动器这边的改动都在 `feat/th175` 的工作树里，没有提交。

**触屏（TOUCH-09、TOUCH-14）。** 启动器的产品目录给 th175 登记了 `inputProfile: "fighting"`、`touchMovementModes: ["joystick","joystick-free"]` 和四个按键的标签：A 擦弹（Z）、B 攻击（X）、C 吸水（C）、D 跳跃（↑）。按键的位值与上一节一致，标签的中、英、日文案加在启动器的 `launcher/messages`。`touchFire` 改成按住 Z。

- `web/launcher-input.mjs` 只接受 100～300 的灵敏度，范围外的值（包括 `NaN` 和字符串）直接报错，不去猜。
- `tools/test_launcher_input.mjs` 加了两条：越界的灵敏度被拒绝，且不影响摇杆；按住的摇杆和按键在 120 次相同快照（角色暂时不能动时启动器发的就是这些）里一直保持，拖动换方向、松手后才抬键。
- 启动器的 `tools/ports/touch-continuity.test.mjs` 对 th175 改为运行这条测试。th175 的拖动是相对按下点的，没有需要重建的目标位置。

**手柄（INPUT-04）。** 宿主本来就用 SDL 的归一化手柄（`SDL_GetGamepadButton`、`SDL_GetGamepadAxis`）按原版 `input.avs` 的 XInput 布局读取。检查只读编译单元，而这段代码在头文件 `tools/probe_sdl.hpp` 里。现在把 `ProbeSDL::gamepad` 的定义移到 `tools/entry_probe.cpp`，头文件只留声明，行为不变。

**画面呈现（DISPLAY-01～03）。** `browser_frame` 的 60 Hz 时钟提成 `tools/frame_clock.hpp`：按 rAF 时间戳累积欠下的步数，最多 4 步，4 ms 的余量让 120 Hz 下抖动的帧也严格隔帧走一步。画面只在走了一步之后绘制，两步之间画布保留上一帧。`tools/test_frame_clock.mjs` 编译并运行 `tools/test_frame_clock.cpp`：

- 60、75、90、120、144、165、240 Hz 下 10 秒都正好 600 步；
- 0～2 ms 抖动时，60 Hz 每帧一步，120 Hz 严格隔帧；
- 掉一帧补两步，长时间卡顿最多补 4 步，`reset` 清掉欠账。

把余量改成 0、上限改成 6、`reset` 改成空操作，测试都会失败。启动器的 `launcher/tests/test-presentation-contract-coverage.mjs` 登记了这份测试。

2026-12-17 起，刷新率是 60 整数倍时，时钟按刷新次数锁定（第 31 篇"按刷新次数锁定"）。测试另加了按面板量到的抖动造的时间戳：60、120、240 Hz 各 12 个起始相位，锁定后没有一个画面挪刷新，每秒仍是 60 步；还测了 119.88、59.94 Hz 的长期步数，以及 120 → 144 → 60 Hz 的切换。把允许的晚到改成 0.5 次刷新、去掉估计值的拉动、不累计拉动、默认不锁定，测试也都会失败。

**即时音效（AUDIO-07）。** 原先所有音效都在 AudioWorklet 的队列里排着，按每个 60 Hz 步混好的块播放（第 31 篇），从播放到出声要等队列攒够 3 步（约 50 ms）。现在一次性的音效直接交给启动器共享的 `common/include/eagler/audio/WebSfx.hpp`，在 Web Audio 上立即开始。

- 规则（`tools/entry_probe.cpp` 的 `web_effects`）：每步混音之前，把刚开始播放的音效交给 WebSfx，条件是非 BGM、只播一次、已完整解码；每个声部用混音器的 serial 作为键，音量是该音的音量乘主音量。
- 循环或多次重复的音效仍留在混音器里，因为 WebSfx 只能循环整个缓冲，不支持原版的循环区间。Web Audio 还没准备好时，所有音效也都照旧走混音器。
- 混音器照常推进这些声部（脚本读得到的位置、播放次数都不变），只是不再把它们加进自己的混音（`Voice::external`）。所以游戏状态和 trace 与以前相同。
- 游戏停掉的声部，WebSfx 也停；自然播完的，等它在 Web Audio 上放完再释放。
- 暂停、切后台和录像的停顿都会让 WebSfx 停住；录像在无声快进后重新同步时，会把 WebSfx 的音效清掉，和 worklet 的处理一样。
- 启动器的音乐、音效两个滑块：外壳提供 `Module.eaglerSetAudioLevels`，worklet 用它分别缩放音乐和它自己混的音效；WebSfx 的音效走启动器自己的音效增益。`tools/test_audio_worklet.mjs` 加了相应的用例，去掉任一缩放都会失败。
- 只有在 eagler-touhou 的树里（或设置了 `EAGLER_COMMON`）构建才会接入 WebSfx；单独构建本仓库时，所有音效照旧走混音器。

**CI 打包。** 启动器的 `launcher/scripts/build-runtime-candidate.mjs` 加了 th175 的配方：用 `build-runtime` 构建，指定 emsdk 7.0.1，依赖放在 `TH175_VENDOR`。

- GIFLIB 现在和 FreeType、着色器工具一样，缺了就按固定的 SHA-256 下载。
- Squirrel 3.1 不下载。构建会核对 `tools/prepare_squirrel.py` 里固定的源码树哈希（47 个文件，经过 `squirrel_as_original` 的修改之后计算），树不一致或缺失都直接报错。
- 在本机跑完整的候选构建时，打包这一步拒绝了 `shader-compiler.mjs`：它按 `-sENVIRONMENT=web,worker,node` 链接，带有 `node:` 导入。现在 `tools/web-shader` 链接出两个文件：随 Runtime 发布的 `shader-compiler` 只支持浏览器；`shader-compiler-node` 供 `tools/test_web_shaders.mjs` 在 Node 里使用。改完之后本机候选构建完整通过（29 个文件，打包成功）。

### 结果

- `ports:check --game=th175 --variant=normal`：接入时是 5/10，现在是 9/10。唯一失败的 normal-presentation 不是 th175 的问题：从上游合入的 th143 在 `test-presentation-contract-coverage.mjs` 里没有登记呈现验证，整个测试文件因此失败。临时把 th143 排除在比较之外后是 10/10。
- 本机候选构建（`build-runtime-candidate.mjs`，不带发布计划）：构建、启动器的 Runtime 检查和打包全部通过，共 29 个文件。`th175.wasm` 为 3,231,389 字节，不带 WebSfx 时是 3,229,487 字节。
- 网页回归：同一份源码带 WebSfx 构建独立版，播放灵梦 Hard 第一关的录像（8,821 帧），与改动前的基准摘要对照。trace 共 196,846,362 字节，188 块全部相同；8,820 帧画面全部相同。两次运行各有 410 个音效经 WebSfx 播放，这个数现在由 `tools/profile_mobile.mjs` 的验证模式统计。
- 原生宿主：抽了 5 项 `regress.sh`（菜单、音乐室、暂停、XInput 按键设置、DirectInput 摇杆），与原版基准逐条一致。
- 单元测试：`test_launcher_input` 10/10、`test_frame_clock`、`test_audio_worklet`（新增启动器音量和 WebSfx 挂起的用例）、`test_web_shaders`（用 Node 版编译器，44 个转换）都通过。
- 启动器：`i18n:check` 通过（2,895 条）。`test-i18n`（页面标题）和 `test-integrations`（th128 的 thprac 声明）在撤掉这次改动后照样失败；另有两个测试文件缺模块。这些都不是 th175 引起的。

## 下一步

1. 真机触屏：在手机上的启动器里确认格斗触屏层：四个按键的标签和位置、按住 C 吸水、双指、切到后台再回来；然后按适配表的步骤补齐 TOUCH-01～16 的手动记录。
2. 手柄：在浏览器里用真手柄确认方向、按钮、热插拔和多个手柄（INPUT-04 的手动部分、INPUT-07）。
3. 高刷新率：在 120、144 Hz 的真实显示器和手机上测逻辑步进和画面节奏（DISPLAY-02），120 Hz 下用 `Module._th175_frame_lock(0|1)` 对照锁定前后，并核对 DISPLAY-04～08。
4. 音效：在真实设备上测按键到出声的延迟（AUDIO-07），确认两个音量滑块各自生效，暂停、切后台、录像倍速和跳转之后没有残留或卡住的音效。
5. CI：
   - 定下 Squirrel 3.1 的来源：要么下载确认后固定压缩包的校验值，要么把 MIT 许可的源码放进本仓库；
   - CI 环境要有 emsdk 7.0.1（其他作品用 6.0.9）、CMake、Ninja，以及提供 `tarfile.data_filter` 的 Python 3.10 以上（`docs/DEVELOPMENT.md`）；
   - 在 CI 上真正跑一次候选构建。
