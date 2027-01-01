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
