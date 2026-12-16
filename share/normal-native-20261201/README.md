# 灵梦、魔理沙 Normal 通关录像（2026-12-01）

两份录像均通过完整故事、结局与新成绩检查，以及 Windows 原版独立完整回放。实际都是零败北、零续关。

| 机体 | 完整录像 | 帧数 | 每 60 帧同步检查 | 文件大小 |
| --- | --- | ---: | ---: | ---: |
| 灵梦 | [reimu-normal-windows-live.rpy](replays/reimu-normal-windows-live.rpy) | 73,351 | 1,222 | 176,279 字节 |
| 魔理沙 | [marisa-normal-windows-live.rpy](replays/marisa-normal-windows-live.rpy) | 69,175 | 1,152 | 231,532 字节 |

两人都完整通过第一话至第六话。上传前重新核对了录像 SHA-256、全部同步检查的原始验收文件、录制/回放最终存档，以及完整故事的资格检查。具体证据见 [verification/](verification/) 和 [manifest.json](manifest.json)。

录像从原版菜单的第一话开始，使用已完成操作练习的私有存档。原版 `is_start_from_beginning` 和 `is_perfect_game` 标志均为 true。最终 `.rpy` 包含从标题到结局的连续输入与必要的初始数据，可独立回放，不依赖训练机器上的分段录像。

[录像清单](manifest.json)记录了各机体的回放结果。[SHA256SUMS.json](SHA256SUMS.json) 可用于校验本目录的其余文件。
