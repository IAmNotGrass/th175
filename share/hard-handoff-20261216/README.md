# Hard 全机体训练交接 · 2026-12-16

北京时间 21:05:51，调度器在处理完已提交的任务后退出。七机体已完成 Hard 零倒地首通。当前任务是继续缩短胜利时间、减少受伤。保留 `hard-records/pause` 即可维持暂停。结束训练不会自动关闭租用实例。

## 暂停时的纪录

下表链接指向各机体的整局最佳录像。首通、当前最佳和各训练切入点都保留在原目录，便于原脚本恢复。胜利帧指最后一关取胜的时刻。录像帧数还包括结算等后续过程。累计损失 HP 只累加关内战斗观测中体力下降的部分，回血不会抵消此前的损失。

| 机体 | 最佳整局录像 | 录像帧数 | 胜利帧 | 累计损失 HP | 刷新次数 | 主采样 | V3 更新步数 | 暂停时练习关卡 |
|---|---|---:|---:|---:|---:|---|---:|---:|
| 芙兰朵露 | [flandre](hard-records/flandre/first.rpy) | 107890 | 105799 | 530 | 0 | V3 | 98725 | 6 |
| 神奈子 | [kanako](hard-records/kanako/record-a.rpy) | 83008 | 80896 | 480 | 1 | V2 | 13419 | 7 |
| 魔理沙 | [marisa](hard-records/marisa/record-b.rpy) | 86314 | 84217 | 410 | 4 | V3 | 23072 | 4 |
| 村纱 | [murasa](hard-records/murasa/first.rpy) | 101974 | 99862 | 502 | 0 | V2 | 26261 | 4 |
| 灵梦 | [reimu](hard-records/reimu/record-b.rpy) | 84545 | 82445 | 380 | 2 | V3 | 28663 | 6 |
| 饕餮尤魔 | [toutetu](hard-records/toutetu/first.rpy) | 170791 | 168692 | 670 | 0 | V3 | 45489 | 3 |
| 依神姐妹 | [yorigami_js](hard-records/yorigami_js/record-a.rpy) | 146286 | 144194 | 580 | 1 | V2 | 26625 | 7 |

七份最佳纪录在产生时均经过 Linux 宿主从标题开始的两次独立回放，结果一致、零倒地、结局和存档结算通过。未在 Windows 原版复核。每个链接旁的同名 JSON 记录原始证据。同步判断范围见 [route.py](route.py) 和 [hard_records.py](v3/hard_records.py)。严禁把任意练习前缀、单关胜利或单次成功当作整局纪录。

## 接手优先级

1. 保留现有七份纪录。魔理沙、灵梦、神奈子、依神姐妹共刷新 8 次。芙兰、村纱和尤魔仍是首通成绩。先对比芙兰第六关末段、村纱第七关、尤魔第三及第八关的有效样本和入场体力。三者此前均出现多次连续 64 批未过关的情况。暂停时的练习关卡随轮换改变。
2. 村纱出现过三次 `no valid story transitions for murasa`，最后一次在 19:38 左右，之后已继续采样。建议先按角色、关卡、切入点和动作记录筛选失败原因。未确认根因。
3. [record_metrics.py](v3/record_metrics.py) 规定胜利帧和损失 HP 都不能增加，至少一项严格改善。这个门槛适合晋级正式纪录。可以另存只改善一项的候选用于探索，独立评估收益。当前尚未实现候选集合。
4. [wide_goals.py](v3/wide_goals.py) 每关训练达到 64 批仍未取得胜利时调用轮换逻辑，依次尝试末关、当前纪录受伤最多的关卡和轮转关卡。整局重新验证从标题开始。暂停日志里的 `STORY_STOP 0 of 7` 统计的是持续优化任务的退出标志。首通进度见 [duel-story/progress.json](duel-story/progress.json)。

## 文件与模型

- [hard-records/progress.json](hard-records/progress.json) 是暂停时的调度状态。每个角色的 `record.file` 指向正式纪录，`input`、`stageBase` 和 `bank` 是继续训练需要的前缀。不要按文件修改时间选择录像。
- `hard-records/candidates/<role>/train.pt` 是 V3 完整检查点，`v2.pt` 是冻结的 V2 参考网络，均含在线网络、目标网络和优化器状态。两者都是神经网络。每个角色独立训练，主采样由 `league.json` 决定。V2 主采样期间 V3 仍更新。模型权重对应暂停时刻，不保证重现历史通关的全部按键。
- [wide_net.py](wide_net.py) 和 [duel_net.py](v3/duel_net.py) 分别实现双层 128 单元 GRU 和双层 288 单元 Dueling GRU。输入是 156 维特征，输出是 6 个动作选项的价值。特征、合法性、随机探索和控制器会共同决定按键。每次独立对局都需重置隐藏状态。
- [wide_memory.py](v3/wide_memory.py) 处理轨迹窗口、优先经验回放和优化更新。[duel_sampling.py](v3/duel_sampling.py) 处理样本分布与体力预算。[wide_host.py](v3/wide_host.py) 使用 [campaign](campaign/) 中的 47 个关卡模板，另有芙兰末段的 [blood_policy.py](v3/blood_policy.py) 与 [flandre_blood.nut](flandre_blood.nut)。
- [snapshot.json](snapshot.json) 记录环境版本、宿主哈希、各机体经验库哈希、样本量和纪录路径。以本目录的真实暂停状态为准。[较早的首通快照](../hard-cloud-20261216/) 是纯推理权重，文件格式不同。

## 离线检查

在本目录下运行。需要 Python、NumPy 和 PyTorch，CPU 即可。原云端使用 Python 3.12.3、NumPy 2.1.3 和 PyTorch 2.5.1+cu124。

```sh
python -B verify_snapshot.py
python -B -m unittest discover
```

检查工具核对入口条件、前缀与整局文件的 SHA-256、录制帧数、验收元数据、模型指纹、在线和目标网络的前向推理以及优化器加载。不会启动游戏或训练。若有私下保留的经验库压缩包，可用 `python -B verify_snapshot.py --memory /path/to/memory-hard-210551.zip` 校验全部七个数据库。加上 `--hosts` 可检查原始宿主文件与挂载清单的字节哈希。

## 在 Linux 上恢复

优先在原云端工作目录继续，保持其资源、经验库和宿主就位。若迁移，先复制本目录到独立可写目录，以免覆盖交接基线。Git 未包含游戏资源、挂载清单、宿主二进制、驱动、构建缓存、完整日志、trace 或大体积经验库。

- 需要配套的 `mounts` 及其指向的私有资源、可执行的 `fast/wide` 和 `fast/sampler`、32 位 SDL3 依赖和 CUDA 环境。两个宿主分别负责采样与回放。构建辅助脚本 `fast.py`、`build_wide.py` 和 `wide_bridge.hpp` 依赖原有源文件、工具链与构建目录，单独克隆此目录无法直接启动游戏。
- 原实例保留 `hard-records/candidates/<role>/experience.sqlite`。迁移时先验证私有经验包，再将其中七个文件按原相对路径放回，勿覆盖其他训练中的数据库。省略经验包会丢失历史样本与优先级，后续采样分布会改变。暂停时的进程内缓存和随机执行时序不会随快照恢复。
- `v3/hard_records.py` 先检查七份首通证据和锁，再读取 `hard-records/progress.json`。保留 `duel-story` 与 `hard-records` 两个目录。原配置每批 8 个分支，全局最多 20 个同时采样的分支。预热、等待和验收进程另计。

仅在获得继续训练的指示后执行以下命令。命令以原云端环境为例，在训练根目录操作。

```bash
set -e
export PATH="/root/miniconda3/bin:$PATH"
export PYTHONPATH="$PWD/v3:$PWD"
export LD_LIBRARY_PATH="$PWD/build/sdl3-32/usr/lib32${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export AE_SLOTS=20 N=8 AE_GRAPH=1 AE_DUEL=1
test -x fast/wide && test -x fast/sampler && test -f mounts || exit 1
test ! -e duel-story/pause
python -B verify_snapshot.py --hosts
python -B -c 'import torch; assert torch.cuda.is_available()'
mv hard-records/pause "hard-records/paused-$(date +%s)"
nohup python -Bu v3/hard_records.py >>hard-records.log 2>&1 </dev/null &
tail -n 20 hard-records.log
```

再次暂停时执行 `touch hard-records/pause`，等日志出现新的 `STORY_STOP` 并确认调度器和采样进程都已退出。运行后纪录和权重会变化，离线快照校验应对原始副本执行。
