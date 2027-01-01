# 优先复验最接近的普通历史函数

当前固定公开规范分别实际运行了两份默认与两份含待定的 Composition、Graphics、Liquid、VSpace。各模块两份完整普通及异常记录完全可复现。依据真实普通差异数，优先检查：Liquid 碰撞查询 2、Composition 普通资源初始化 3、Liquid 粒子权重 6、Graphics 普通 PixelShader 删除析构 9、Composition 两个普通资源删除析构各 10、VSpace 初始化 12。后者几项经独立源码和普通静态语义复核，没有新的自然源码证据；不为了差异小而尝试编译器或调用顺序改造。

| 独立候选 | 实际默认（两次） | 实际含待定（两次） | 原目标与新目标 |
| --- | --- | --- | --- |
| initializeResource：捕获同一次高度返回并供两角使用 | 349/809/66 | 349/818/74 | 差 3 → 3，完整记录全部不变 |
| Liquid hitTestCallback：自然浮点坐标转换，去掉只为编译器的分支 | 50/131/18 | 50/134/18 | 差 2 → 345，长度不同 |
| Particle::computeWeights：第二轮明确每邻居一次半径读取 | 50/131/18 | 50/134/18 | 差 6 → 6，完整记录全部不变 |
| Particle::computeWeights：独立分类/压力写入顺序 | 50/131/18 | 50/134/18 | 差 6 → 375，长度不同 |

所有原已通过部分和异常节逐项保持，强化默认复审均退出0，原待定诊断仍退出1。除表中各自己的目标记录外没有普通结果变化。前四个候选源码补丁均 dry-run。两个结果完全相同的候选没有带来任何新匹配证据，不进入规范；两个恶化的候选退回。没有改比较范围、编译器或正常业务合同。

普通合成复验由根代理重新编译运行：

- 高度值：规范和候选各16组正尺寸、两份宽高、四角和 provider 一次调用。
- 碰撞坐标：8193个普通整数列、32772个有限正半径网格映射，旧表达与自然转换完全相同。
- 粒子半径：645组有限普通公式逐位相同，规范和候选均为实际公开源码片段。
- 粒子最终状态：645组普通分类、压力及清零约定逐位相同；合成测试不观察紧邻两个写入，不能替代真实历史证据。

这些都是普通功能与源码清晰度证据，不是新增字节。

```sh
python3 -IB test_initialize_height.py BASE_COMPOSITION_CPP CANDIDATE_COMPOSITION_CPP
g++ -std=c++17 -O2 -msse2 synthetic-hit-column.cpp -o /tmp/hit-column-test && /tmp/hit-column-test
python3 -IB test_weights_radius.py BASE_LIQUID_CPP CANDIDATE_LIQUID_CPP
python3 -IB test_weights_tail.py BASE_LIQUID_CPP CANDIDATE_LIQUID_CPP
```

本目录独立候选与规范分离。既有命中查询旧编译器特殊表达虽可自然简化，但当前不以清理为由牺牲固定历史验收；未来若需要纯可移植清理，应另立目标。
