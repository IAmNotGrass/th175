# 第三轮扩展源码复审候选（未合入）

本目录的生成器严格绑定当前公开基线的完整 SHA-256，输出文件必须尚不存在；不会覆盖输入、不会运行游戏，也不会自动应用候选。当前保留新候选，按一项一项的历史匹配与异常证据分别接受或退回。

```
python3 -IB matching/review-candidates/round3/prepare_round3.py --help
python3 -IB matching/review-candidates/round3/prepare_round3.py csv . /tmp/csv-candidate.cpp
```

主审实际重新生成并核对全部 12 个候选（5 个非音频与 7 个音频）的完整 SHA-256；组合音频方案必须在相应的独立方案分别通过后才验。composition 基线由已公开的 D01 补丁与原源重放后散列一致。

| 候选 | 局部目标 | 已有独立源级验证（尚非历史验收） |
| --- | --- | --- |
| csv | 六个增删回调的两组按参数数目展开的清单 | Windows x86 预处理 987 token 完全相同；2 次完整语法检查；1,440 组合成轨迹 |
| vspace | 两个接触列表迭代的共同扫描 | 9,103 组合成索引、扫描序列、修改长度等对照 |
| capture | gameobject 七组重复捕获逻辑 | 完整原文件反向展开及四种负控 |
| texture | dynamictexture 三组相同绑定序列 | 完整原文件反向展开及三种负控 |
| composition | 八处脚本实例创建与释放钩子装配 | Windows x86 全源语法通过、反向展开、88 个合成轨迹 |
| audio-AudioAPI / audio-OGG | 去除两处反向 ABI 偏移，用具体成员地址 | 各自局部标题和独立候选；真实历史编译待验 |
| audio-AudioAPI-direct / audio-OGG-direct | 同一改进的直接传参替代方案 | 必须独立历史复验，不能假设等价源码会产生原机器码 |
| audio-both / audio-both-direct | 组合两个局部地址变更 | 仅在各自单项通过后运行 |
| audio-release | 五个完全同构的释放、清空序列 | 保留特殊 logger 与其他有序操作；真实持有契约仍待审 |

任何重构发生历史退化，不会合入活动模型。源级验证不证明真实栈、所有权、线程语义或原游戏运行情况。
