# 训练须知（给接手的 AI）

本机（`huawei-arch`）上正在跑的是 **剛欲な挑戦（挑战模式）通关搜索**。这份文件说明它在做什么、怎么看、怎么停、出了问题怎么查。另一条线是租用机器上的 Hard 纪录续训，见文末。

写于 2026-12-17 15:50。最新进度以 `challenge/STATUS.md` 为准（每分钟刷新）。

## 先读这几条规矩

这些规矩来自启动这项工作的会话和用户本人，接手后照样遵守：

- 共享目录是 `/home/grass1337/Projects/th175-re`。**只写 `work/autoplay-models/`**。
  - 例外：`work/autoplay-in/from-autoplay-20261217/` 下可以新建文件。
- 不改任何被 git 跟踪的文件。不提交，不推送，不切分支，不用 `git stash`。
- 另一个会话在改 `tools/entry_probe.cpp`、`web/eagler-shell.mjs`、`tools/build-eagler.mjs` 和 `tools/recorder/`。不要碰这些文件。
- 不运行会从源码重建宿主或网页版的命令，比如 `run_entry_probe.py`、`build_web_probe.py`。本目录自己的 `host/build.py` 只读仓库源码，输出到本目录，可以用。
- autoplay 分支不能合进 main，除非用户另外要求。
- 要下载东西（pip 包等），先问用户。
- 密码由用户自己输，不要代输。
- 只停自己启动的进程，用 pid 停。

## 目标和策略

**目标（用户定的）：** 第一轮只求通关，不管速度和伤害。七个角色，每个角色分 easy、normal、hard 三档。

**做法：不训练网络，用现有模型做分叉搜索。** 理由如下：

- 模型直接打（零样本）只能赢 0 到 3 场，全部死于血量耗尽（表见 `challenge/README.md`）。挑战一共约 19 场，输一场就结束，没有续关。
- 搜索利用了宿主能在任意帧 fork 的能力。宿主把已有路线重放到末尾，从那里分叉出 10 局，每局都是角色模型自己在打（第一局贪心，其余带 epsilon 噪声）。哪局没挨打就打赢了，路线就接上那局；都挨打了，就退回到挨打前若干帧换个分支再试。打法完全来自模型，搜索只负责挑运气好的分支、避开致命的那一下。
- 训练网络要几天到几周，而且模型在单场里本来就打得过对手，只是 19 场累积下来扛不住。

**资源分配：**

- 同时跑 11 路搜索，每路一次 10 局，每层最多 2 批（`challenge/jobs.json`）。
- 本机 22 线程，平时负载约 25 到 35，没有空闲的核。
- 队列顺序：先 easy 七个角色，再 normal 七个，最后 hard 七个。某一路通关后，看护进程自动补上队列里的下一路。
- easy 内部按离通关的远近排序。

## 怎么看进度

```bash
cat /home/grass1337/Projects/th175-re/work/autoplay-models/challenge/STATUS.md
```

表里每一行是一路搜索，各列含义：

- `level`：路线层数；
- `hp`：路线末尾的血量；
- `hits`：一路上认了几下；
- `enemy`：最后一层在打谁；
- `route updated`：最后一次推进的时间。

`state` 有三种：`cleared` 是通关，`running` 是在跑，`waiting` 是排队。

更细的信息：

- `challenge/logs/search-<角色>-<难度>.out`：搜索日志。每层一行 `level … extend/replay`，每批一行，每次接上路线一行 `NEXT/REWIND/ACCEPT`。
- `challenge/logs/supervise.out`：看护进程的启动、退出和重启记录。
- `challenge/search/<角色>-<难度>/search.jsonl`：每批的 JSON 记录。
- 有一局打到结局时，日志里先出现 `DONE level …`。搜索随即把这条路线从第 1 帧单独重放一遍（不带 agent），读宿主写出的 `save.dat` 里这个角色、这一档的挑战成绩（`LOCAL_CHECK`），要 5 到 6 分钟。
  - 有成绩，才写 `clear.json` 和 `<角色>-<难度>-challenge.rpy`，日志里出现 `CLEAR`。
  - 没有成绩，记 `CLEAR_UNVERIFIED`，接着试别的选项。
  - 核对时，各路线自带的初始存档里都还没有挑战成绩（15:50 查过），所以读到的成绩一定是这次重放打出来的。

挑战的对手顺序（大约）：begin、marisa、kogasa、yamame、yuugi、kanako、murasa、kogasa_w、kanako_w、jyoon、marisa_b、yamame_b、utuho、niwatari、toutetu（连战）、b_toutetu，最后 okina_vs。中途随机插入灵梦（第 5 到 9 场）和芙兰（第 10 到 12 场）。路线到了 `b_toutetu`，就离通关不远了。

## 启动、停止、改配置

所有命令都在 `work/autoplay-models/challenge/` 下执行。Python 用 `../.venv/bin/python`。它会报一个 `sys.prefix` 的 RuntimeWarning，不用管。

**启动看护进程。** 同一时间只能有一个，靠 `supervise.lock` 保证：

```bash
cd /home/grass1337/Projects/th175-re/work/autoplay-models/challenge && setsid nohup ../.venv/bin/python -B supervise.py >> logs/supervise.out 2>&1 < /dev/null &
```

看护进程每分钟做这几件事：

- 读一次 `jobs.json`；
- 按顺序启动没通关的任务（`search.py … --resume`），最多同时 `max_running` 个；
- 搜索进程退出后，30 秒后重启；10 分钟内退出三次的，要等 10 分钟再重启。等待重启的任务照样占着名额，队列后面的任务不会顶上来；
- 写 `status.json` 和 `STATUS.md`。

**机器重启后不会自动恢复。** 15:13 就因为 KDE 重启丢过一次进度，要手动重新运行上面那条命令。所有进度都在磁盘上，`--resume` 会从最深那层接着跑。每一路续跑时，先要单核把整条路线从头重放一遍，路线越长越慢，约 4 到 6 分钟。

**停止。** 给看护进程发 SIGTERM。它会先停掉各路搜索，各路搜索再停掉自己的宿主：

```bash
kill -TERM $(cat /home/grass1337/Projects/th175-re/work/autoplay-models/challenge/supervise.lock)
```

停完以后，用 `pgrep -fa 'fast-ext/wide mounts'` 确认没有剩下的宿主。

**改配置。** 直接改 `jobs.json`，一分钟内生效，例如改顺序、改 `max_running`、增删任务。被删掉的任务会被停掉。`width` 和 `batches` 的改动，只对下一次启动的搜索生效。

**单跑一路**（不经看护进程，调试用）：

```bash
../.venv/bin/python -B search.py kanako --difficulty easy --width 10 --batches 2 --resume
```

搜索进程开头把 OMP、OpenBLAS、MKL 的线程数设成了 1。别去掉：不设的话，每个进程会吃 4 到 5 个核，每批从 2 秒变成 1 到 2 分钟。

## 搜索的细节

代码在 `challenge/search.py`。agent 由 `challenge/challenge.py` 生成：角色最后一关的战役模板，加上挑战导航（标题、选角、关掉说明、拿道具、结算、结局）。

**每一层的流程：**

1. 宿主停在当前路线的末尾（切点），fork 出 10 局。
2. 每局在三种情况下停下：第一次掉血（`CH_HIT`）；没挨打打赢、到了下一个间幕（`CH_CUT`）；15,000 帧都没结果（`CH_STALL`）。
3. 从这一批里挑一个选项，按以下顺序：
   - **next**：有一局没挨打就赢了。路线接到间幕。
   - **rewind**：最晚挨打的那局，退回挨打前 120、300、600 帧（其他局只退 120 帧），接到那里。接上的那一帧用模板的检查点（`AE_CHECKPOINT`：帧号、关卡、血量、敌人血量、水量、能量、Boss 阶段）。fork 出的局一开始就核对这个检查点，对不上就报错。
   - **accept**：两批都躲不开，只好认这一下，从挨打那一帧接着搜。挨打后血量为 0 的局不算。
4. 选项按上面的顺序排好，一个个试。一个都不剩时，退回上一层（`BACKTRACK`）。
5. **STUCK 规则：** 如果最好的选项只剩 accept，而上一层还有没试过的 rewind，就先回上一层，换一个更早的分支。
6. 结局（`CH_FINAL`）之后，停滞限制放宽到 4 倍。

**EXTEND（15:00 加的，速度提升的关键）：**

- 宿主分叉完会停在切点等命令。`EXTEND <按键文件> <新切点>` 让它把选中那局的按键接到重放里，往前走到新切点，再分叉。
- 所以每层只走新增的几百到几千帧，用时 0.2 到 4 秒；原来每层要从第 1 帧重放，要 4 到 5 分钟。
- 回退（backtrack）或续跑（resume）时，才会新开宿主从头重放。
- 这个功能的宿主是 `host/fast-ext/wide`，用 `host/build.py --out host/fast-ext --only wide` 编译。核对过：
  - 同一切点、同一种子，新旧宿主跑出的日志逐行相同；
  - EXTEND 到下一切点后跑出的日志，和新宿主直接重放那条路线逐行相同。
- `host/fast/wide`（老宿主）还留着，`train/fast` 链接到它，别覆盖。

**路线文件：**

- `route-N.rpy` 是第 N 层的完整录像，从第 1 帧开始的按键。
- `route-N.json` 记录切点、血量、检查点、敌人、道具、`sha256`。
- 续跑时会核对 `sha256`。
- 选了新分支后，比它深的层会被删掉。

## 通关之后：在原版上核对

搜索产出的 `.rpy` 是本地宿主录的，没有同步哈希。正式成绩要在原版游戏上回放，读出存档里的挑战结果：

```bash
python3 -I verify_original.py search/<角色>-<难度>/<角色>-<难度>-challenge.rpy <角色> <难度>
```

运行前要注意三点：

- 它调用仓库的 `tools/run_recorder.py`，在 Proton 下开原版游戏。**游戏窗口会出现在用户桌面上**，要先告诉用户。
- `tools/recorder/` 正在被另一个会话修改。运行前先确认 `run_recorder.py` 不会从源码重建录制器；拿不准就先问启动会话（th175 主会话）。
- 这个脚本还没实际跑过。

结果写在录像旁边：`-original.json` 和 `-original-save.dat`。成功时，存档 0 号槽的 `gouyoku_result[难度][角色]` 里应该有记录。

## 已知问题和排查

- **路线重放与采样不一致（kanako-normal，15:22）。** 第 74 层某一局采样时打得好好的，把它的按键接成 `route-75.rpy` 再从头重放，游戏在约 120,582 帧就结束了，到不了切点 121,086。同一局的另一个回退点也一样。第 71 层也出现过一次：退 120 帧的分支失败，退 300 帧的分支正常。
  - 现在的处理：宿主起不来或 EXTEND 失败时记 `HOST_FAIL`，丢掉这一层，回退换分支；agent 出错会记 `CH_ERROR <原因>`。搜索进程不会再因此崩溃。
  - 15:50 复查：用老宿主把 `route-75.rpy` 重放两次，两次都在 `FRAME_PUMP frames=120582 vmstate=0` 停下。`vmstate=0` 表示游戏脚本自己跑完退出了，可见是跑偏到了标题画面并选了退出，而且每次都一样，不是偶发的。`route-74.rpy` 能正常走到它的切点 120,555。所以问题出在第 74 层那一局的按键上：fork 出的局实际打出来的结果，和把它的按键接上后重放的结果不一样。
  - 原因还没查清。复现命令见下面"手动重放一条路线"。
  - 为此，通关前会先在本地完整重放核对一遍（见上面"怎么看进度"）。
- **孤儿宿主。** 搜索进程被杀时，如果宿主正在初始重放，以前会留下来一直跑。15:45 已修：`Host` 在初始化或 EXTEND 时被中断，会杀掉整个进程组。
- **写路线时被杀。** 如果进程刚换上 `route-N.rpy`，还没写 `route-N.json` 就被杀了，两者的 sha 对不上。续跑时会停在这一层之前，从上一层接着跑，日志里有 `does not match its json`。
- **空目录。** `search/` 下 normal 和 hard 的一些目录只有 `route-0`，是 15:52 看护进程的名额漏洞让它们短暂启动过一下，已修，不影响后面续跑。万一还有，用 `pgrep -fa 'fast-ext/wide mounts'` 查。看各宿主的父进程：父进程是 `systemd --user` 的就是孤儿，可以杀。
- **hp 很低的路线。** 比如 20 血。挨一下 20 伤害就死，所以 accept 会被排除，只能靠 rewind 推进，进度会慢。单场里只挨一下的话，到这场结束会回满；连续挨打才会留下永久伤害。挑战模式里拿不到加血上限的道具（`life_max` 100 起步，道具池只在 ≤16 时才放 life_maxup）。
- **某一路长时间不推进。** 看 `STATUS.md` 的 `route updated`，再看日志里是不是一直在同一个切点附近 `REWIND`，或者反复 `BACKTRACK`。可以考虑：
  - 加大 `jobs.json` 里的 `width`（更多分支，更费 CPU）；
  - 把它在队列里往后放，先让别的跑。
- **手动重放一条路线**（不经搜索，看能不能走到切点）：

  ```bash
  cd /home/grass1337/Projects/th175-re/work/autoplay-models/train && SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_RENDER_DRIVER=software TH175_NODRAW=1 AE_FORK_AT=<切点> fast/wide mounts lib/script/boot.nut --sdl --invoke-main --startup --play ../challenge/search/<角色>-<难度>/route-<N>.rpy --user-data <临时目录> --frames <切点+1000> --no-liquid-streams < /dev/null 2>&1 | grep -a 'READY\|FRAME_PUMP\|SUMMARY'
  ```

  输出里有 `READY <切点>` 就是走到了。

## 文件地图（`work/autoplay-models/`）

| 路径 | 内容 |
|---|---|
| `TRAINING.md` | 本文件 |
| `INDEX.md` | 模型来源、哈希、本机验证、重建宿主、租用机器的完整记录 |
| `challenge/` | 挑战模式：`challenge.py`、`search.py`、`supervise.py`、`jobs.json`、`STATUS.md`、`verify_original.py`、`README.md`（零样本结果和挑战机制） |
| `challenge/models/<角色>/` | 搜索用的模型快照（11:23 从租用机复制，sha 已核对） |
| `challenge/saves-flandre/` | 芙兰专用存档。挑战要求 A、B、C 三个结局，补上了 A、B |
| `host/` | 采样宿主：`build.py`（打补丁编译）、`src/`、`fast/`（老宿主）、`fast-ext/`（带 EXTEND） |
| `train/` | 交接包的可写副本，宿主在这里运行（`mounts`、`fast/`、`rectrace.py`、`route.py` 等） |
| `.venv/` | CPU 版 torch 2.15、numpy |
| `remote/` | 上传到租用机器的文件和启动脚本 |
| `diagnose/REPORT.md` | Hard 纪录训练停滞的诊断，以及对刷纪录流程的改动 |

## 另一条线：租用机器上的 Hard 纪录续训

这条线要的是"又快又好"：刷新各角色 Hard 战役的整局纪录。它和本机的挑战搜索互不相干。

- 机器：AutoDL，RTX 4080，25 核。`ssh -p <private-ssh-port> root@<private-training-host>`，已经配了密钥，不用密码。
- 训练进程是 `python -Bu v3/hard_records.py`（15:41 仍在跑，已运行 6 小时 43 分）。
- 训练目录是 `/root/autodl-tmp/th175/train`，日志是其中的 `hard-records.log`。
- 设置、核对结果和历次改动见 `INDEX.md` 的"在租的机器上续训"和 `diagnose/REPORT.md`。
- 租用机器按时计费，结束训练不会自动关机，关不关由用户决定。
