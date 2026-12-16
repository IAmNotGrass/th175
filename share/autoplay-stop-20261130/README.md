# Easy 录像（2026-11-30）

此前的[芙兰朵露、村纱通关录像](../easy-native-20261129/)继续保留。

| 机体 | 录像 | 实际结果 | 帧数 | 每60帧同步检查 |
| --- | --- | --- | ---: | ---: |
| 依神姐妹 | [完整 Easy](replays/yorigami_js-easy-windows-live.rpy) | 连续7关、结局及新成绩；1次败北 | 95,072 | 1,584 |
| 神奈子 | [完整 Easy](replays/kanako-easy-windows-live.rpy) | 连续7关、结局及新成绩；1次败北 | 92,143 | 1,535 |
| 饕餮尤魔 | [最远连续录像，未通关](replays/toutetu-easy-furthest-incomplete.rpy) | 连续通过1–7关，到第8关内部phase4（从0计数）失败；整局2次败北 | 123,169 | 2,052 |

三份故事录像均已在 Windows 原版独立回放，同步检查全部通过，规范化后的最终存档一致。饕餮尤魔的故事录像止于第 8 关。同步检查每 60 帧一次，详情见 [验收记录](verification/)。

## 分段录像

为兼容原有路径，以下 6 份录像仍放在各机体的 checkpoints 目录。第 8 关练习胜利只覆盖该关，不能计作整局通关。

- [kanako / tail-prefix.rpy](models/kanako/checkpoints/tail-prefix.rpy)
- [toutetu / continuous-through-stage7.rpy](models/toutetu/checkpoints/continuous-through-stage7.rpy)
- [toutetu / phase1-prefix.rpy](models/toutetu/checkpoints/phase1-prefix.rpy)
- [toutetu / phase2-prefix.rpy](models/toutetu/checkpoints/phase2-prefix.rpy)
- [toutetu / stage8-practice-win.rpy](models/toutetu/checkpoints/stage8-practice-win.rpy)
- [yorigami_js / tail-prefix.rpy](models/yorigami_js/checkpoints/tail-prefix.rpy)

[录像清单](manifest.json)记录了各机体的回放结果。[SHA256SUMS.json](SHA256SUMS.json) 可用于校验本目录的其余文件。
