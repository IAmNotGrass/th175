# 第四轮独立防御性候选

本目录的全部候选**尚未作为历史匹配源码接受**。它们不是对第 1–3 轮重构的自动附加，也不直接改活动源文件。固定源基线为公开提交 `8006b343f1d6ec30194157b35a2b35c4c0716f97`；当前工作分支的后续改动可能使部分文件摘要不同，遇到不一致必须从固定基线准备，不自动重定位。

```
python3 -IB matching/review-candidates/round4/prepare_hardening.py --help
python3 -IB matching/review-candidates/round4/prepare_hardening.py plang-command BASELINE_ROOT OUTPUT
```

主审独立确认 8 份完整源基线/候选 SHA-256 及反向源一致性；子代理合成正负对照和证据见 CONTRACT_REVIEW.md。原始历史兼容性允许怎样处理非法输入是独立问题。

- fileparser-root / input-root：空服务或 root 使用已有失败码，正常注册流程不变；真实部分注册/引用事务仍未知。
- lexical-null-alloc：只改变返回空的分配失败，清回部分 source；没有改变抛异常路径，真实调用者失败契约未知。
- plang-texture：已知 query 失败时不解引用或释放非空失败输出，正常成功绑定及释放保持；同步及失败写入的所有权仍未证实。
- plang-command：goTo/goSub 两条字符串获取路径遇负返回直接传播，成功但空用已有错误；借用有效期和宿主错误文本未验证。
- gameobject-cycle：拒绝自身/祖先循环父链；不尝试修补已有损坏链，也不决定子树删除政策。
- random-seed / random-linked-seed：普通和 linked 是配对的防护范围；只有数值读取成功才使用种子，失败保留提供者状态，不发明默认种子及 lastError 文本。

各候选相互独立，不合并到当前活动源码。第 3 轮可证同义的候选仍按原验收标准推进。

D08/D15 独立合成脚本实际主审复跑通过；对应种子补丁为固定公开旧基线的两份源修改，不能与当前已改变的共享注册策略无审查叠加。

```sh
python3 -IB matching/review-candidates/round4/test_d08_d15_contracts.py BASELINE_ROOT SEED_CANDIDATE_ROOT
```

## 第四轮防护候选实际历史复验

下面的每项候选都在固定公开源码基线之上实际独立复编两次。所有编译运行结束后恢复原工作模型；既有的历史函数比较入口没有为候选修改过。两次结果一致的含义是观察到的退化可重复，而不是候选通过。

| 局部防护 | 原有插件函数 / 登记 / 异常节 | 两次候选通过的插件函数 | 具体退化 |
| --- | ---: | ---: | --- |
| D02 fileparser root | 28 / 88 / 0 | 27 | registerBindings |
| D07 input root | 73 / 421 / 4 | 72 | registerScript |
| D13 plang texture | 78 / 315 / 56 | 77 | Instance::render |
| D14 plang command | 78 / 315 / 56 | 76 | goTo 与 goSub |
| D09 lexical null alloc | 66 / 159 / 16 | 65 | Lexical::reset |
| D04 gameobject cycle | 71 / 105 / 16 | 70 | GameObjectAPI::addChild |
| D15 random seed（两份源配对） | 23 / 35 / 0 | 22 | script seed |

七项均实际退出 1，两次均拒绝。未进一步链接失败候选，不假设其完整映像行为；源码仍是已经匹配的历史模型。这些候选具体的失败路径在可移植、安全的行为设计轨道上仍有价值，但不能成为兼容性通过的依据。此验收不把发现的原有不安全前提自动判为历史建模错误，也没有关闭对应的原台账项目。

新增 `graphics-write-free`：仅在 Buffer::write 不同长度重新分配时清除刚释放的旧地址，使分配抛出后的清理不重释。正常成功路径的合成模型等同；历史函数未验，不解决 resize、计数策略、调用者失败处理或长度截断。

D07 固定当前宏基线的独立合成脚本 `test_d07_root_guard.py` 已由主审再次执行，15 个回调与 207 个键常量的现有序列保持，225 个控制通过；真实历史两次 72/73 已拒绝。脚本仅描述非法 root 防御，不证明其它注册错误可回滚。 

```sh
python3 -IB matching/review-candidates/round4/test_d07_root_guard.py BEFORE_HEADER CANDIDATE_HEADER matching/input/keys.hpp
```
