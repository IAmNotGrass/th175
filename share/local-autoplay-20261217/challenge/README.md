# 剛欲な挑戦（挑战模式）自动通关

这里用 7 个角色现有的模型打挑战模式，第一轮目标只是通关，不追求速度和伤害。模型快照在 `models/<角色>/`（11:23 从租用机复制，sha 已核对）。

## 文件

| 文件 | 作用 |
|---|---|
| `challenge.py` | 生成挑战用的 agent.nut：角色的战役模板（最后一关那份）加上挑战导航；也能从标题画面一路跑到结束（`challenge.py reimu --difficulty easy`） |
| `search.py` | 分叉搜索：宿主重放已有路线，在路线末尾分叉出一批局，挑最好的那局接到路线上（`search.py reimu --difficulty easy --width 10 --batches 2 --resume`） |
| `supervise.py`、`jobs.json`、`STATUS.md` | 看护进程、任务队列、每分钟刷新的进度表 |
| `verify_original.py` | 通关录像在原版（Proton）上回放，读存档里的挑战成绩 |
| `summarize.py` | 汇总 `runs/*/summary.json` |
| `saves-flandre/` | 芙兰专用存档：在 oracle 挑战存档的 0 号槽里补上 flandreA、flandreB 两个结局 |
| `runs/`、`logs/` | 零样本整局运行 |
| `search/<角色>-<难度>/` | 搜索结果：`route-N.rpy` 是第 N 层的路线，`route-N.json` 是这一层的状态，`search.jsonl` 是每批的记录；通关时生成 `<角色>-<难度>-challenge.rpy` 和 `clear.json` |

## 挑战模式要点（来自反汇编的脚本）

- 入口：`story_select` 里关卡值 99 → `reset_begin_gouyoku` → `gouyoku_<角色>_stage1`。挑战要求这个角色有结局记录（芙兰要 A、B、C 三个结局都有）。
- 对手：`stage_list` 一共约 19 场，中途按随机插入灵梦和芙兰；toutetu 是连战；最后是 b_toutetu。
- 输一场就结束（`挑戦失敗`），不能续关。血量从上一场带下来。
- 每场之间奥奥给 3 件道具，碰到就拿。`gouyoku_interlude` 只在 `session_data.life_max <= 16` 时才会把 life_maxup 放进道具池，而 life_max 是 100 起步，所以挑战里永远拿不到回血道具。
- 单场之内伤害会部分回复：单独挨一下，到这场结束会回满；连续挨打才会留下永久伤害。
- 挑战说明的覆盖画面要按 X（button6）关闭，按 Z 关不掉。
- 标题画面的难度是 -1/0/1（easy/normal/hard），左右键切换，两头循环。

## 零样本结果（模型直接打，不做搜索）

| 角色 | easy | normal | hard |
|---|---|---|---|
| reimu | 赢 3 场，输给勇仪 | 赢 3 场，输给勇仪 | 赢 1 场，输给小伞 |
| marisa | 赢 3 场，输给勇仪 | 赢 3 场，输给勇仪 | 赢 1 场，输给小伞 |
| kanako | 赢 3 场，输给勇仪 | 赢 2 场，输给山女 | 赢 1 场，输给小伞 |
| murasa | 赢 3 场，输给勇仪 | 赢 2 场，输给山女 | 赢 1 场，输给小伞 |
| yorigami_js | 赢 3 场，输给勇仪 | 赢 2 场，输给山女 | 赢 2 场，输给山女 |
| flandre | 赢 2 场，输给山女 | 赢 1 场，输给小伞 | 赢 1 场，输给小伞 |
| toutetu | 赢 1 场，输给小伞 | 赢 1 场，输给小伞 | 0 场，输给魔理沙 |

这一轮全部输在血量耗尽。

## 搜索怎么做

见上一层的 `TRAINING.md`：搜索流程、EXTEND、看护进程、通关核对、已知问题都在那里。

## 注意

- 搜索进程开头把 OMP/OpenBLAS/MKL 线程数设成 1。不设的话，每个驱动进程会吃 4 到 5 个核，每批从 2 秒变成 60 到 160 秒。
- 这些路线是宿主录的 .rpy，没有同步哈希，正式成绩要在原版上回放核对。
