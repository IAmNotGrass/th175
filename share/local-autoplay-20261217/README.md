# 本机 autoplay 代码与文档（2026-12-17）

2026-12-18 从本机 `work/autoplay-models/` 整理出的代码与文档。
按用户要求，本次只提交代码、说明和任务配置；模型、录像、搜索状态及其结果保留在本机。
原始训练目录未作修改，没有启动或恢复训练。

## 内容

- `train/`：较新的 Hard 刷纪录程序和测试。
- `train-local/`：另一份本地续训代码，保留其独立实现及已知测试失败。
- `challenge/`：挑战导航、分叉搜索、看护程序、任务配置及说明。
- `host/`：本地采样宿主的构建程序和基线源码，包括 EXTEND 支持。
- `diagnose/`：训练停滞的诊断程序和报告。
- `remote/`：已有的部署与检查脚本。
- `INDEX.md`、`TRAINING.md`：原有交接与操作说明；导出的文档隐去了私有训练主机和 SSH 端口。

原有说明中关于模型、成绩和路径的描述是历史背景，不表示本目录包含这些数据。
本目录没有新的通关验收结果。游戏资源、存档、挂载清单、二进制、日志、经验数据库、
虚拟环境、凭据和本地搜索进度均不属于这次提交。

## 验证

- 较新的 `train/`：已有的 47 项离线单元测试全部通过。
- `train-local/`：35 项中 32 项通过，以下 3 项原有失败保持现场：
  `test_flow.Pace.test_earlier_stage_slack_per_stage_left`、
  `test_flow.Pace.test_totals_and_viable`、
  `test_flow.Scheduler.test_depth_climbs_wraps_and_resets`。
- Python 文件完成语法检查；没有启动游戏、训练或原版回放。

`MANIFEST.json` 记录每个归档源文件的大小、SHA-256 和导出前的 SHA-256。
除文档中隐去私有连接信息外，代码及文档保持原样。

## 后续使用

脚本依赖原机器上的 `work/autoplay-models/` 布局和私有运行数据。
如需恢复到新环境，先准备本分支已有的 `share/hard-handoff-20261216/` 基线，
再按此处各副本分别覆盖代码。未重复提交基线中没有变化的 campaign 模板。
请在独立目录操作，避免覆盖已有的模型与训练现场。
