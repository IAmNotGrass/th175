# 公开占位与提供者边界索引（代表性）

`ledger.json` 是代表性索引（初始 28 个稳定 ID，当前 30 个），并非全工程占位数、原版恢复清单或历史匹配统计。记录范围包括模式候选、诊断链接替身、宿主/第三方 ABI 与未证实的生产提供者。不能因为支持体返回零、名称是 reserved/unused、或公共声明没有方法体，就推断生产功能一定缺失或要求项目自写。真正提供者须按项目自有、外部 ABI/库分别确认；合法 probe 和未使用的外部槽可以是永久边界。

初始 28 条的公开源码/证据 marker 已对固定公开提交 `d4855cd590ff6cb117c798bd7f880fe027a479d0` 分别检查。该 ref 是人工/独立公开核对的记录，并不是下方 linter 自证的结果，也不代表以后本地文件一定来自该 Git 树。

新增 `fileparser.service-type-identity` 的三个公开文档 marker 单独在固定公开提交 `25cacfb63a11142fb175e7b9ed255f31038cd772` 核对；该条仍为 open，未重新验收初始 28 条。此处没有将任何其他候选结果计为本条关闭或历史匹配。

新增 `regex.host-error-boundary` 的两个公开文档 marker 单独在固定公开提交 `8d7b0b450c79542cce0723242d9a97834f56f0dc` 核对；该条仍为 open，局部审查的通过结论保留，未重新验收其余 29 条。

状态：`open` 尚需证据；`pending` 有模型但完整历史比较未闭合；`verified_candidate` 独立验收但未合入规范；`boundary_documented` 有意的 ABI/测试/构建边界；`closed` 仅指本条所述范围，须另附公开关闭证据。Closed marker 存在不等于客观关闭，仍需独立人工核对实际证据及适用固定验收，不由 linter 代替。

## 本地只读 marker-presence linter

```sh
python3 -IB /path/to/ledger-directory/verify.py --root /path/to/repository
# 可选：与明确提供的前版账本核对旧稳定 ID 是否被删除
python3 -IB /path/to/ledger-directory/verify.py --root /path/to/repository --previous /path/to/prior-ledger.json
```

只读检查引用文件、精确文本 marker、基本字段、重复 ID 及 closed 的独立证据 marker。不写源、不执行目标、不合并候选、不访问网络或 Git；默认 **没有** 跨版本防删除检查，必须实际传入 `--previous` 才检查旧 ID。仓库现有只读 CI 在指定分支的相关 push 上校验 checkout HEAD 与 push 事件一致，并与存在的各直接父提交及 push-before 账本比较稳定 ID；历史来源不可用时失败，只有确无旧账本时才执行不带 `--previous` 的 lint。此门不覆盖所有分支或完整历史，也不独立验证各条记录中的人工审查 ref、客观关闭或源码验收。合法 probe 应隔离于正式目标；真实候选需独立授权、完整历史对照和复审，不能将 marker 检查当作字节验收或源码晋升。
