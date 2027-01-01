# FileParser 共享 ScriptApi 与 Ref 联合阶段

这是独立审查接受的联合重构候选，不是 canonical 变更，也不新增历史匹配覆盖。目标是让脚本接口与正常引用释放使用同一份已观察到的三槽 Ref 前缀，避免两个独立候选同时改写 lifetime.cpp。

## 应用顺序

1. 从此候选发布前的 canonical 源码（a115dff1bb6ca9a5f2298ddd2c2adc27fd821b9a）开始。
2. 先应用已发布 ScriptApi 阶段的源码补丁 [fileparser-shared-service.patch](../fileparser-shared-script-abi/fileparser-shared-service.patch)（5d298096da9e42247c9b966ff131d45701326562）。
3. 再应用本目录的 [joint-reconciliation.patch](joint-reconciliation.patch)。它相对于第 2 步，仅修改 script_api.hpp、script.hpp、lifetime.cpp，并新增 fileparser_ref.hpp。**不要再叠加此前独立的 [shared-ref.patch](../fileparser-shared-ref/shared-ref.patch)**：联合补丁已协调其重叠部分。

## 验收及边界

- 基线和联合候选使用相同的固定验证器与编译配置，分别执行双 default、双 pending；八份实际报告全部通过。88 条既有结果及 17 个调试单元均保持，新增历史覆盖 0 字节。
- 两组既有源码审查门均通过；联合阶段通过独立审查者对源码、报告及对象身份的复核。
- 作者侧和独立审查者均完成普通 i686 布局静态检查；11 个修改后的翻译单元产出正常 i686 源码对象。作者侧纯合成常规接口测试在 O0/O2 通过；独立审查者的合成可执行程序受本地沙箱限制未运行。未执行原游戏、真实 VM 或目标程序。
- 保留 ScriptApi 阶段的五个直接 host query 输出槽，包括 typed 输出转换。真实 host 聚合器、provider 完整定义与输出契约，以及完整普通构建链接尚未闭合。本次不宣称原作者完整生产结构已经恢复，也不把独立候选验收误计为生产联编或新增匹配。
