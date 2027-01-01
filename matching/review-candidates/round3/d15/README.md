# D15 随机模块：两个互斥的局部候选

先使用当前工作分支公开的原有两份脚本源，独立试验共享服务 helper 或别名 helper，不能叠加。两个版本均保持原有回调注册、弹栈和引用持有顺序，均未解决真实 VM 错误或重复注册的资源契约。

- `shared-registration-source.patch` 只保留源码和工具输入路径分发的差异，不包含任何实际本地配置内容。
- 共享候选本地还须在授权模块配置的 `[ltcg]` 头文件列表（`headers`）及独立链接输入列表（`inputs`）各登记一次新增的 `script_registration.hpp`。其余配置保持完全不变。两份正式配置不在公共分支；不能用猜测的配置替代。
- `alias-fallback.patch` 不需额外配置，独立保持两个路径自己的 helper；不是主候选叠加补丁。
- `test_d15_registration.py` 从真实候选源提取回调代码，使用自写合成接口编译、执行差分；包括注册失败和操作间服务引用变化的模拟，检查函数状态、轨迹、模拟栈和引用计数。主审在独立环境重新运行两次，各 7,442 组通过（每组两次初始化），共享候选同时核对合成输入路径路由。未使用真实游戏对象。

```
python3 -IB matching/review-candidates/round3/d15/test_d15_registration.py BASELINE_ROOT CANDIDATE_ROOT
```

两个候选均未通过实际历史双编和链接，暂不合入。后续不能把模拟的失败行为当作已确认的真实脚本失败恢复契约。
