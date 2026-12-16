# 神奈子、村纱 Normal 通关录像（2026-12-02）

两份录像均完整通过第一话至第七话，零败北、零续关。正确结局、新增结局计数和 Normal 成绩均已检查，并通过 Windows 原版独立完整回放。

| 机体 | 完整录像 | 帧数 | 每 60 帧同步检查 | 文件大小 |
| --- | --- | ---: | ---: | ---: |
| 神奈子 | [kanako-normal-windows-live.rpy](replays/kanako-normal-windows-live.rpy) | 81,819 | 1,363 | 350,786 字节 |
| 村纱 | [murasa-normal-windows-live.rpy](replays/murasa-normal-windows-live.rpy) | 88,257 | 1,470 | 223,242 字节 |

上传前重新读取原始回放验收状态，核对全部同步检查、录像 SHA-256、录制与回放的最终存档，并重新执行完整故事与结局资格检查。验收详情见 [verification/](verification/)。游戏和播放器指纹见 [manifest.json](manifest.json)。

`.rpy` 是从菜单至结局的连续输入录像，含必要初始数据和同步检查，可独立回放，不依赖训练机器的分段文件。需要支持容器格式 2、recorder 4 以及 `VBND` 压缩初始化块的播放器。不要删除回放必需块来缩小文件。

[录像清单](manifest.json)记录了各机体的回放结果。[SHA256SUMS.json](SHA256SUMS.json) 可用于校验本目录的其余文件。
