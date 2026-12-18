# autoplay 分支的模型与配套文件

> 接手本机上的训练（剛欲な挑戦通关搜索），先看 `TRAINING.md`。

- 来源：`origin/autoplay` @ `045f1699795f0e9b8c901a995509540610edc30f`（提交时间 2026-12-16 21:14:13 +0800，当天取出）。
- 方式：`git archive`，没有检出、切分支或合并。保持原来的 `share/...` 相对路径。`work/` 被 git 忽略。
- 合计 178 个文件，183,477,821 字节（175.0 MiB）。哈希**没有对不上的**。
- 复查：在本目录运行 `sha256sum -c --quiet SHA256SUMS`。

## 批次

| 目录 | 引入提交 | 取了什么 | 文件数 | 大小 |
|---|---|---|---:|---:|
| `share/hard-cloud-20261216/` | `d22ed96` | 14 个纯推理权重、`model.py`、`manifest.json`、`README.md`、`.gitattributes` | 18 | 33.9 MiB |
| `share/hard-handoff-20261216/` | `045f169` | 整个目录：带优化器的检查点、训练代码与配置、关卡模板、纪录与前缀录像 | 160 | 141.1 MiB |

`hard-handoff` 是更新的一批（暂停于 21:05:51，`hard-cloud` 导出于 12:41:42）。要最新权重用它。

## 核对了什么

- 全部 178 个文件：内容与分支上的 git 对象一致。
- `hard-cloud` 的 14 个模型：`manifest.json` 里的 SHA-256、字节数、参数量、`policyHash` 全部一致。`model.py`、`README.md` 等在 manifest 里没有哈希，只按 git 对象核对。
- `hard-handoff` 没有逐文件 SHA-256 清单。改为核对内部证据：
  - 检查点里在线网络的指纹与自带的 `sha256` 字段一致（14 个）；
  - 角色、结构名、identity 与 `goals.json` 一致；
  - V3 更新步数与 `snapshot.json`、`progress.json` 一致，`train.pt` 指向的 V2 指纹与 `v2.pt` 一致；
  - 纪录录像和续训前缀的 SHA-256 与 `progress.json` 一致；`.pt` 的 zip CRC 正常。
- 装 torch 之后的验证（2026-12-16）见"本机能否验证、训练"一节：`verify_snapshot.py`、27 个单元测试、28 个网络的加载与前向对照，全部通过。

## hard-cloud-20261216：纯推理权重（FP32，仅在线网络）

角色、版本、参数量、更新步数取自 `manifest.json`。`*` 是导出时的主采样网络。

| 角色 | 版本 | 参数量 | 更新步数 | 大小（字节） | SHA-256（前 16 位） | 一致 |
|---|---|---:|---:|---:|---|---|
| 芙兰朵露 `flandre` | v2 | 219,014 | 16,116 | 879,653 | `f701b3055f08164f` | 是 |
| 芙兰朵露 `flandre` | v3 * | 1,046,023 | 75,256 | 4,188,117 | `fa08c7a54d2db6c0` | 是 |
| 神奈子 `kanako` | v2 * | 219,014 | 4,466 | 879,653 | `dd396cfed77cf09b` | 是 |
| 神奈子 `kanako` | v3 | 1,046,023 | 4,485 | 4,188,117 | `0b3ea3243caca65a` | 是 |
| 魔理沙 `marisa` | v2 * | 219,014 | 11,037 | 879,653 | `9edbe37aae0dc4bb` | 是 |
| 魔理沙 `marisa` | v3 | 1,046,023 | 12,480 | 4,188,117 | `b618a1f4ec4644b3` | 是 |
| 村纱 `murasa` | v2 | 219,014 | 12,281 | 879,653 | `44593e6b4a27dbc6` | 是 |
| 村纱 `murasa` | v3 * | 1,046,023 | 13,439 | 4,188,117 | `d18efd8d94a63025` | 是 |
| 灵梦 `reimu` | v2 * | 219,014 | 14,733 | 879,653 | `a9d43a2fb7b791ca` | 是 |
| 灵梦 `reimu` | v3 | 1,046,023 | 15,183 | 4,188,117 | `a4e6f8891a15e89d` | 是 |
| 饕餮尤魔 `toutetu` | v2 * | 219,014 | 15,930 | 879,653 | `117832c56e71a8c5` | 是 |
| 饕餮尤魔 `toutetu` | v3 | 1,046,023 | 21,827 | 4,188,117 | `9e63502b793cfaf6` | 是 |
| 依神姐妹 `yorigami_js` | v2 | 219,014 | 11,563 | 879,653 | `120c76efded43069` | 是 |
| 依神姐妹 `yorigami_js` | v3 * | 1,046,023 | 14,391 | 4,188,117 | `b3baebd5263de369` | 是 |

路径：`share/hard-cloud-20261216/models/<角色>/v2.pt`、`v3.pt`。V2 是双层 128 单元 GRU，V3 是双层 288 单元 Dueling GRU。

## hard-handoff-20261216：训练检查点（在线网络 + 目标网络 + 优化器）

路径：`share/hard-handoff-20261216/hard-records/candidates/<角色>/`。这一批没有 manifest，更新步数读自检查点本身（V3 与 `snapshot.json` 一致），参数量按在线网络张量统计。`*` 是暂停时的主采样网络。

| 角色 | 文件 | 版本 | 参数量 | 更新步数 | 大小（字节） | SHA-256（前 16 位） | 一致 | 在线权重与 hard-cloud |
|---|---|---|---:|---:|---:|---|---|---|
| 芙兰朵露 `flandre` | `v2.pt` | v2 | 219,014 | 16,116 | 3,518,174 | `0e3134a4afa39439` | 是 | 相同 |
| 芙兰朵露 `flandre` | `train.pt` | v3 * | 1,046,023 | 98,725 | 16,752,940 | `e2f1125dd74abd33` | 是 | 不同（继续学过） |
| 神奈子 `kanako` | `v2.pt` | v2 * | 219,014 | 4,466 | 2,723,010 | `a8b5b0aa6eeb07e5` | 是 | 相同 |
| 神奈子 `kanako` | `train.pt` | v3 | 1,046,023 | 13,419 | 16,752,940 | `03ea241301e7e4b5` | 是 | 不同（继续学过） |
| 魔理沙 `marisa` | `v2.pt` | v2 | 219,014 | 11,037 | 3,518,174 | `9a9805761b541fa8` | 是 | 相同 |
| 魔理沙 `marisa` | `train.pt` | v3 * | 1,046,023 | 23,072 | 16,752,940 | `1280ef8965b5e03c` | 是 | 不同（继续学过） |
| 村纱 `murasa` | `v2.pt` | v2 * | 219,014 | 12,281 | 3,518,174 | `746edd7720baed25` | 是 | 相同 |
| 村纱 `murasa` | `train.pt` | v3 | 1,046,023 | 26,261 | 16,752,940 | `fe771e8c87c8668a` | 是 | 不同（继续学过） |
| 灵梦 `reimu` | `v2.pt` | v2 | 219,014 | 14,733 | 3,518,174 | `d93e2107ccbb97c0` | 是 | 相同 |
| 灵梦 `reimu` | `train.pt` | v3 * | 1,046,023 | 28,663 | 16,752,940 | `6caf2d262f562037` | 是 | 不同（继续学过） |
| 饕餮尤魔 `toutetu` | `v2.pt` | v2 | 219,014 | 15,930 | 3,518,174 | `2a64ca947c4396a3` | 是 | 相同 |
| 饕餮尤魔 `toutetu` | `train.pt` | v3 * | 1,046,023 | 45,489 | 16,752,940 | `a080ce8915322a02` | 是 | 不同（继续学过） |
| 依神姐妹 `yorigami_js` | `v2.pt` | v2 * | 219,014 | 11,563 | 3,518,174 | `7ff1b46d644fe46a` | 是 | 相同 |
| 依神姐妹 `yorigami_js` | `train.pt` | v3 | 1,046,023 | 26,625 | 16,752,940 | `0b3c150feef60e3e` | 是 | 不同（继续学过） |

完整哈希在 `SHA256SUMS`。每个角色目录里还有 `league.json`（主采样选择）。

## 交接包里的最佳整局录像

| 角色 | 文件（`hard-records/<角色>/`） | 整局帧数 | 胜利帧 | 累计损失 HP | 与 hard-cloud 那份 |
|---|---|---:|---:|---:|---|
| 芙兰朵露 | `first.rpy` | 107,890 | 105,799 | 530 | 同一份 |
| 神奈子 | `record-a.rpy` | 83,008 | 80,896 | 480 | **新录像**（原 84,400 帧 / 480 HP） |
| 魔理沙 | `record-b.rpy` | 86,314 | 84,217 | 410 | **新录像**（原 100,118 帧 / 420 HP） |
| 村纱 | `first.rpy` | 101,974 | 99,862 | 502 | 同一份 |
| 灵梦 | `record-b.rpy` | 84,545 | 82,445 | 380 | **新录像**（原 91,186 帧 / 410 HP） |
| 饕餮尤魔 | `first.rpy` | 170,791 | 168,692 | 670 | 同一份 |
| 依神姐妹 | `record-a.rpy` | 146,286 | 144,194 | 580 | **新录像**（原 147,272 帧 / 580 HP） |

分支 README 称七份都在 Linux 宿主独立回放过两次。三份"同一份"已在第二十六轮（notes/22）用原版核对过；四份新录像在 2026-12-16 用原版核对，结果见下节。

## 四份新录像的原版核对（2026-12-16）

做法：原版（Steam 版 game.exe，Proton，`tools/run_recorder.py`）逐份回放。选项与 `work/autoplay-in/hard_full_chain.sh` 的基准相同：`--trace --no-record --liquid-frame-sync --liquid-diagnostic-from 1 --vspace-log --speed 8`。脚本和结果在 `verify-original/`。这几份录像没有同步哈希，实体边界（VBND）也只录了一部分，所以改为核对：

1. 原版放完全部帧，中途没有退出；
2. 原版 trace 里的剧情事件（`_plang_createvm` 打开的 `data/event/script/<事件>.pl`）与记录的事件列表顺序一致，结局正确；
3. 每一关开始和胜利的帧号与记录的分关帧号相差同一个常数（原版早一帧建 VM，所以是 −1）；中途只要倒地、续关或走了别的路线，帧号就会错开；
4. 原版写出的最终 `save.dat`（回放时重定向到 `work/oracle/game/replays/playback/`）与记录的 `finalSave` 逐字节相同。

先用之前核对过的旧录像校准：旧神奈子 18 个事件全对、每关偏移都是 −1；旧村纱（已知在原版第五话走岔）缺了第五话胜利之后的全部事件，第 3 条能把它查出来。

| 角色 | 录像 | 原版放完 | 剧情事件 | 每关帧偏移 | 原版胜利帧 | 最终存档 | 结果 |
|---|---|---|---|---|---:|---|---|
| 神奈子 | `record-a.rpy` | 83,008 / 83,008 | 18/18，顺序一致 | 7 关全为 −1 | 80,895 | 逐字节相同 | 通过 |
| 魔理沙 | `record-b.rpy` | 86,314 / 86,314 | 17/17，顺序一致 | 6 关全为 −1 | 84,216 | 逐字节相同 | 通过 |
| 灵梦 | `record-b.rpy` | 84,545 / 84,545 | 18/18，顺序一致 | 6 关全为 −1 | 82,444 | 逐字节相同 | 通过 |
| 依神姐妹 | `record-a.rpy` | 146,286 / 146,286 | 18/18，顺序一致 | 7 关全为 −1 | 144,193 | 逐字节相同 | 通过 |

- 灵梦记录的事件列表多一个 `-`：观测脚本在第一个事件之前的占位符，旧录像也有，原版没有对应脚本。
- 存档里四个角色的结局次数和通关次数都比录像内嵌的起始存档多 1，Hard 分数和用时也已写入。
- 续关不经过被追踪的原生调用，trace 里数不出来。第 3、4 条已经能排除它。
- 原版 trace 留在 `work/oracle/runs/hardrec-<角色>/`（共约 16 GB），以后可以作为 `host_compare.sh` 对照宿主的基准。这次没有跑宿主和网页版。
- 录制器用的是 21:15 构建的 `work/recorder/build`。它包含另一个会话未提交的改动，只是给液体帧同步加计时日志、给启动器加开关，不影响回放。

## 怎么加载

需要 PyTorch。本机已在 `work/autoplay-models/.venv` 装了 CPU 版 torch 2.15.0 和 numpy 2.5.5（Python 3.14），不动系统 Python。原云端用 Python 3.12.3、NumPy 2.1.3、PyTorch 2.5.1+cu124；CPU 即可推理。

纯推理权重，在 `share/hard-cloud-20261216/` 下运行（`-B` 避免在解出的目录里写 `__pycache__`）：

```bash
cd work/autoplay-models/share/hard-cloud-20261216
/home/grass1337/Projects/th175-re/work/autoplay-models/.venv/bin/python -B
```

```python
import torch
from model import load

policy = load("flandre", "v3")          # 或 "v2"
with torch.inference_mode():
    q, hidden = policy(torch.zeros(1, 1, 156))   # [批次, 时间, 156]
```

交接检查点是一个字典（`role`、`identity`、`schema`、`online`、`target`、`optimizer`、`updates`、`sha256`、`oldHash`）。参数名与 `model.py` 的网络一致，同一目录下可以这样读：

```python
import torch
from model import Policy

doc = torch.load("../hard-handoff-20261216/hard-records/candidates/flandre/train.pt",
                 map_location="cpu", weights_only=True)
policy = Policy("v3")                    # v2.pt 用 Policy("v2")
policy.load_state_dict(doc["online"])
policy.eval()
```

- 输入 156 维：60 维离散状态独热编码 + 96 维额外观测。输出是 6 个高层选项的 Q 值，不是按键。
- 实际操作还要训练器的特征提取、合法动作掩码和按键策略。跨独立对局要重置隐藏状态。
- 交接包的离线检查（会运行分支代码）：在 `share/hard-handoff-20261216/` 下用上面的 python 跑 `-B -E -s verify_snapshot.py`、`-B -E -s -m unittest discover`（结果见下节）。
- 续训步骤见该目录 `README.md`。它还需要 git 里没有的宿主二进制、游戏资源和挂载清单。

## 本机能否验证、训练（2026-12-16 查）

本机：Core Ultra 7 155H（22 线程）、30 GB 内存、Intel Arc 核显，没有 NVIDIA 显卡。系统 Python 3.14 没有 torch、numpy、pip。验证用的虚拟环境在 `work/autoplay-models/.venv`（约 1.0 GB）：torch 2.15.0+cpu 来自 download.pytorch.org/whl/cpu，numpy 2.5.5 来自 PyPI。

**验证：全部通过（2026-12-16）。** 都在 CPU 上跑，几秒钟。临时文件写到 scratchpad。跑完后 `SHA256SUMS` 仍全部对上，解出的目录里没有多出文件。

| 检查 | 内容 | 结果 | 记录 |
|---|---|---|---|
| `verify_snapshot.py` | 七个角色：首通证据、暂停标记；`v2.pt`、`train.pt` 的角色、结构和指纹；在线、目标两套网络的前向推理（含带隐藏状态续跑）；AdamW 状态加载；V3 引用的 V2 指纹；更新步数；续训前缀和纪录录像的哈希；录像帧数；验收元数据；47 个关卡模板 | `Snapshot OK` | `verify-snapshot.log` |
| 单元测试 | `python -m unittest discover`：血符策略、剧情切入、Dueling 迁移、末段练习、前缀池、纪录门槛、网络扩宽，共 27 项 | 27/27 OK | `unittest.log` |
| `check_models.py`（本目录） | `hard-cloud` 14 个推理权重用 `model.load` 加载，参数量与 manifest 一致；3×80 帧随机输入得到有限的 Q 值；逐帧带隐藏状态跑与整段跑最大差 1.5e-5（float32 舍入）。`hard-handoff` 14 个检查点的在线网络装进 `model.Policy` 与训练器自己的类（`wide_net.Network`、`duel_net.Dueling`），Q 值和隐藏状态完全相同（差 0）；交接包的 7 个 `v2.pt` 与 `hard-cloud` 的 V2 输出完全相同 | 28/28 通过 | `check-models.log`、`check-models.json` |

- `verify_snapshot.py --hosts` 要核对云端宿主二进制的哈希，本机没有这些文件，没跑。
- `--memory` 要私有经验库压缩包，本机没有，没跑。
- torch 和 numpy 版本比云端新（2.15 / 2.5 对 2.5.1 / 2.1.3）。权重和优化器状态照常加载，所有检查都过了。

**续训。** 下面是 2026-12-16 的情况。第 1 项已经由重建的采样宿主解决，见下一节。当时缺三样：

1. **采样宿主的源码。** `fast/sampler`、`fast/wide` 是 `fast.py`、`build_wide.py` 给仓库里的 `tools/entry_probe.cpp` 打补丁后编出来的。补丁要找的分叉采样代码不在 main，也不在 autoplay 分支，包括 `pid_t pid=fork();` 和 `replay.replay=false;`，以及环境变量 `AE_FORK_AT`、`AE_OBSERVE`。`probe_trace.hpp` 的 4 处锚点也只找到 1 处。这份源码只在云端机器上。`build_wide.py` 自己的两处锚点（`agent_load`、`agent_env`）本机源码里有。
2. **CUDA。** `wide_goals.py` 要求 `torch.cuda.is_available()`。推理用 CUDA Graph 和锁页内存（`wide_graph.py`）。`wide_net.py`、`duel_net.py`、`wide_memory.py` 里还有约 10 处 `.cuda()`。要在本机跑，就得改成 CPU，或 Intel XPU（torch XPU 版约 884 MiB）。
3. **经验库。** 七个 `experience.sqlite` 不在 git 里，没有它们只能从空库开始。README 说明这样采样分布会变。

其余本机都有：32 位 SDL3 宿主的编译配置（`work/entry-probe/build-sdl.json`）、游戏资源、生成 `mounts` 的 `run_entry_probe.py`。一次更新是 32 条轨迹窗口过一遍约 100 万参数的双层 GRU，CPU 算得动。速度和本机能同时开几个采样分支，都还没测。

## 重建的采样宿主（2026-12-17）

云端实例没了，`fast/sampler`、`fast/wide` 和它们的源码一起丢了，所以按训练代码的用法在本机重写。

- `host/build.py`：用 `a7a2168` 的 `tools/entry_probe.cpp`、`probe_*.hpp`（已解到 `host/src/`）打补丁后编译，输出 `host/fast/{sampler,wide}`。选 `a7a2168` 是因为 autoplay 分支没改过 `tools/`，交接包 `fast.py` 要找的 4 处 `probe_trace.hpp` 锚点也只在这一版里都有。只读用了 `work/entry-probe/build-sdl.json` 的编译命令和其中的 `.o`、`work/vendor`，共享目录里的源码和产物都没动。
- 补上的行为，按训练代码的用法推出来：
  - agent 返回的 `@STAGE7 <内容>` 写成 `stage7 sample <内容> frame <n>`，`@TH175REC_STOP` 结束本局；
  - agent 换键时记一行 `PAD <帧> <键码>…`；
  - `AE_OBSERVE=1` 时 agent 在回放中只观察；
  - `AE_FORK_AT=<切入帧>` 时回放到该帧，输出 `READY`，再按标准输入给的宽度 fork 出各分支，结束时输出 `DONE <宽度> <成功数>`；
  - 照搬 `fast.py` 的 `AE_SLOTS` 槽位锁；
  - fork 前关掉音频设备，保证只有一个线程；
  - 丢掉切入帧以后的实体边界种子；
  - `TH175_NODRAW` 下像素着色器不经 GL，只保留名字和常量。原训练命令里没有 `--shader-map`，用的又是软件渲染器，这一步是必需的。
- `train/`：交接包的可写副本，多了指向 `host/fast/` 的 `fast/` 和 `mounts`（`work/entry-probe/mount.tsv` 的副本）。其余和 `share/hard-handoff-20261216` 逐字节相同；测试产物已清掉。

**核对结果（全部在本机，CPU）：**

| 检查 | 结果 |
|---|---|
| 观察模式回放灵梦 `record-b`（84,545 帧，`route.verify`） | 事件序列、结局、结算和最终存档的 SHA-256 都与纪录相同；该纪录已在原版上核对过。用时 76 秒。 |
| 七个角色从暂停时的切入点各 fork 一批 8 个分支（`host/smoke_sample.py`，调用交接包自己的 `wide_host.Host`，用 CPU 版推理代替 CUDA Graph） | 全部通过 `wide_host` 自己的检查：切入帧的检查点数值一致，两个贪心对照分支的日志逐字相同，决策与转移对齐。前缀回放 29–145 秒，每批 1–28 秒。结果在 `smoke/`。 |
| 由采样时记下的按键重建录像再回放（`host/check_compose.py`，即训练器造纪录和送审时的 `route.compose`），神奈子 8 个分支 | 自机和敌人的体力逐帧与采样时相同，包括最后倒下的那一帧。 |
| 交接包的学习器 `wide_memory.learn`（duel 模式），在 CPU 上用新建的空经验库，魔理沙 3 批 | 能写入经验库并完成更新，损失 0.89 → 0.85 → 0.78。检查点写在 scratchpad 的副本里，`train/` 里的检查点没有改动。 |

- 七个角色从暂停点出发的 7×8 个分支，**没有一个过关，全部倒下**。这和诊断报告的结论一致：卡在这些切入点上打不过去。
- 回放速度约 900 帧/秒/核。
- GPU 不是瓶颈：学习一次更新在 CPU 上约 0.2 秒，采样占绝大部分时间。
- 还没测的：CUDA 那条路（`wide_graph.py` 的 CUDA Graph），要在租的机器上测。
- 2026-12-17 改了刷纪录流程（见 `diagnose/REPORT.md` 的“流程改动”），并在副本 `train-local/` 上用 CPU 跑通了完整主循环（`host/run_local.py`）。
- `host/build.py --portable DIR` 编出可以在别的 Linux 上运行的版本（`remote/fast/`），自带本机的 32 位 glibc 和 SDL3，libm 的结果和本机一致。

## 在租的机器上续训（2026-12-17 开始）

机器配置：AutoDL，RTX 4080 32G，25 核 CPU 限额，Ubuntu 22.04，Python 3.12.3、PyTorch 2.5.1+cu124、NumPy 2.1.3，这些版本和原来的云端相同。训练目录是 `/root/autodl-tmp/th175/train`，日志写在其中的 `hard-records.log`。

开训前在这台机器上核对过的项目：

| 检查 | 结果 |
|---|---|
| 上传文件 | SHA-256 都和本机相同。 |
| `remote/fast` 宿主（自带本机的 32 位 glibc） | 能运行。 |
| 35 个单元测试、`verify_snapshot.py` | 通过。 |
| CUDA Graph 推理和 CPU 前向的比对（`remote/check_cuda.py`，7 个角色的 V2 和 V3，各 40 步） | 最大误差 7.6e-6，2,508 个动作选择全部一致。 |
| 观察模式回放灵梦、依神姐妹、神奈子的当前纪录（`remote/check_verify.py`） | 事件、结局、结算、最终存档和 SHA-256 都与证据相同。用时 85–138 秒。 |

- **ffmpeg：** 本地宿主靠 `/usr/bin/ffmpeg` 解码 OGG，所以在那台机器上用 apt 装了 Ubuntu 的 ffmpeg 4.4。它解出的 26 首曲子每首比本机的 ffmpeg 9.1 长 64–1,092 个采样（1–23 毫秒）。上面三份纪录照样完全复现；而且采样和送审都在同一台机器上，结果自洽。
- **速度：** 开训后 6.5 分钟跑了 85 批，没有报错，约为本机的 3 倍。显卡占用约 1%。
- **并发设置：** 交接包原配置是 `AE_SLOTS=20 N=8`，在这台机器上只用到 25 核里的约 15 核。原因有两个：
  - 分支有约 40% 的时间在等推理结果；
  - 一个角色换切入点时，要先用单核回放 1–5 分钟的前缀，这段时间它的 8 个分支名额都空着。

  各组设置的实测结果（`remote/start.sh` 的默认值已改为 44/12）：

  | 设置 | 平均用核 | 稳定期分支数/分钟 |
  |---|---:|---:|
  | `AE_SLOTS=20 N=8` | ~15 | 没测 |
  | `AE_SLOTS=32 N=8` | ~18 | 没测 |
  | `AE_SLOTS=44 N=8` | 19.2 | 152 |
  | `AE_SLOTS=44 N=12` | 23.0 | 182 |

  44/12 下 Python 进程约占 70% 的单核，峰值时已经顶到 25 核的限额。
- 05:33 检查：神奈子、魔理沙、村纱刷新了纪录，另外四个角色卡住。05:40 改了选深度和放行过关的规则，见 `diagnose/REPORT.md` 的“05:33 检查和第二次改动”。
- 08:25 检查：05:40 之后神奈子、灵梦各刷新 2 次，村纱、魔理沙各 1 次。芙兰、饕餮、依神姐妹的最后一关仍然 0 次过关。08:57 加了“纪录路线通道”（`v3/record_starts.py`）：从纪录自己在最后一关的路线上取起点让网络接着打，从 Boss 最后阶段往前挪。见 `diagnose/REPORT.md` 的“08:25 检查和第三次改动”。
- 2026-12-17 09:04 给 th175 主会话的录像：`work/autoplay-in/from-autoplay-20261217/`。内容是五份 12-16 之后的新 Hard 纪录，带 `MANIFEST.md`。VBND 不全程，没开 liquid-frame-sync。

## git 里没有的东西

- 七个经验回放库 `experience.sqlite`（压缩后合计 353,707,681 字节，约 354 MB）不在分支上。README 说它们在原云端实例，另有私有压缩包 `memory-hard-210551.zip`。丢了会失去历史样本和优先级。
- README 还写明：结束训练不会自动关闭租用的实例。

## 没有取的

- `hard-cloud-20261216/replays/`：七份录像已在 `work/autoplay-in/hard-full/`。
- 只有录像和录像验收记录的目录：`autoplay-stop-20261130`（其中 `models/` 下只剩 `.rpy` 前缀）、`easy-native-20261129`、`hard-native-20261215`、`human-3`、`normal-native-20261201`/`02`/`03`/`11`、`story-marisa-1`。
- 更早的表格式 Q-learning 导出、录制策略和训练设置，已被 `bee1710` 从分支删掉，只在历史里：`autoplay-models-20261211/`（106 个文件，约 29 MB），以及 `autoplay-stop-20261130`、`normal-native-20261201`/`02`/`11` 里的 `models/` 文件。需要时例如：

```bash
git archive 'bee1710^' share/autoplay-models-20261211 | tar -x -C work/autoplay-models/
```
