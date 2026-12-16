# 芙兰与尤魔 Normal 通关录像

两份录像均在 Windows 原版中连续完成全部故事章节、结局与成绩保存，零倒地、零续关。无 AI 控制的完整独立回放全部通过，规范化最终存档一致。

| 机体 | 完整录像 | 帧数 | 字节 | 同步检查 |
|---|---|---:|---:|---:|
| 芙兰朵露 | [flandre-normal-windows-live.rpy](replays/flandre-normal-windows-live.rpy) | 67,696 | 260,343 | 1,128 |
| 饕餮尤魔 | [toutetu-normal-windows-live.rpy](replays/toutetu-normal-windows-live.rpy) | 119,345 | 477,535 | 1,989 |

同步检查间隔为 60 帧。芙兰的完整剧情入口由原版保存 Normal 成绩与新增通关计数，原版不写时间排名。验收要求全部六关及结局 B，并额外核验新增通关计数。尤魔八关、正确结局及新 Normal 成绩和时间排名均已核验。校验摘要及哈希位于 `manifest.json`。

使用本仓库 Windows replay mod 启动器的 `--play` 参数加载 `.rpy`，游戏构建必须匹配录像内的标识。录像包含回放所需初始存档。

[录像清单](manifest.json)记录了各机体的回放结果。[SHA256SUMS.json](SHA256SUMS.json) 可用于校验本目录的其余文件。
