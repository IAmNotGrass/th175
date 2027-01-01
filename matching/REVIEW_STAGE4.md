# 第四步跨模块源码抽查

2026-12-28。抽查 15 个模块的 30 个已匹配函数。独立读码后，整合复核判定 **10 个通过、10 个待审、10 个退回**。已修正两类声明问题。当前证据不足以恢复大批量匹配。

通过只覆盖所列函数的责任范围。待审表示还要查调用约定或调用者。退回表示已能指出具体的声明、控制流、资源处理或读写问题，需要返工或补上能排除该路径的证据。后两类都不计源码完成。这些结论限于静态 C++ 模型，不能据此判定原游戏运行时一定会出现某个错误。

## 抽样与独立读码

从 pass12m 两份已通过且结果一致的记录选取 plugin 行。排除已做过试点的 font_ft、vspace，剩余 15 个模块共 1,192 个登记插件函数。逐模块先选名称不以 `avs_` 开头的最大函数，同长度取最小 RVA。再对其余函数按 `stage4|映像SHA256|模块名|十进制RVA` 的 UTF-8 字节计算 SHA-256，取摘要最小者。第二项允许导出函数。读码前固定名单，未替换样本。每个模块在下表按上述顺序列两行。

九名代理分组先读源码和声明，整合时再查宿主、调用者、反汇编和复编结果。抽样侧重大函数，各模块权重相同，不能用 10/30 估算游戏整体源码质量或逆向进度。

## 这轮修正了什么

1. [CSV 类注册](fileparser_sq/register.cpp#L29)与行注册实现共用 [registerRows 声明](fileparser_sq/csv_api.hpp#L46)。删除 readcell.cpp 复制的无用声明，其中一条将返回值误写为 void。两次新构建的 18 个对象逐一相同。与改前相比，只有 register、readcell、rowreg 三个调试对象摘要变化。88 条登记结果不变。
2. 将 gameobject、composition、lang_cgs、regex、system、plang 及样本外旧试点 vspace 的 `newSlot` 返回类型统一为 `int`。参数、调用约定和调用流程不变。先在 gameobject 单独对照，两种声明都通过 105 条登记项及异常节。最终选择依据是宿主服务表和实现。七个模块修改后双编，主对象摘要均与修改前相同。旧试点单独复核了 197 条登记及 2 项待定结果，未加入抽样分母。

### 宿主证据

[服务标识与函数表](lang_squirrel3.1/model.cpp#L16)对应本地 x86 历史映像。对象首部为 4 字节虚表指针，后接函数指针数组。下表偏移均以服务对象起点计。RVA 是宿主中的入口地址。

| 字段 | 偏移和索引 | 依据 | 对调用方的影响 |
| --- | --- | --- | --- |
| newSlot | 0x170，91 | [槽赋值](lang_squirrel3.1/model.cpp#L818)与[声明](lang_squirrel3.1/model.cpp#L665)指向 0xa150。0xa177、0xa1f4 设置 −1，0xa1a0 清零，0xa23f 将状态送入 EAX 返回。 | 支持 32 位整数状态。若干提前返回绕过 0xa23a 的弹栈调用。仅改声明无法证明注册失败时栈仍平衡。 |
| getFloat | 0xf0，59 | [已匹配函数 0x9950](lang_squirrel3.1/model.cpp#L428)在类型检查失败时返回 −1，写输出在检查之后。 | liquid 只检查参数数量，类型错误可能使局部值保持未初始化。 |
| getString | 0xe8，57 | [槽赋值](lang_squirrel3.1/model.cpp#L784)指向 0x99f0。失败分支从 0x9a26 跳至 0x9a38，越过 0x9a36 的输出写入，以 −1 返回。 | plang、system、regex 要逐个查上游的参数校验。 |

0xa150 和 0x99f0 在宿主登记表中仍为 external。本次静态核对调用约定与失败路径，没有将它们新增为匹配函数。状态返回的证据不能唯一确定原工程的 typedef 名称。

## 逐函数复核

| 模块 | 源码入口 | RVA | 结论 | 理由及未决项 |
| --- | --- | --- | --- | --- |
| audio_xa2 | [OGG::setLevel](audio_xa2/model.cpp#L310) | 0x3490 | 通过 | 先保存音量，语音对象存在时按增益和 0.5 倍系数更新。借用期间由调用方保证对象存活。 |
| audio_xa2 | [PCM::query](audio_xa2/model.cpp#L437) | 0x4c00 | 通过 | 固定返回失败，不写出参、不增引用。调用者只能在成功时使用结果。 |
| composition | [initializeCompositionScripts](composition/model.cpp#L2545) | 0x13e00 | 待审 | 借用根 VM，注册 21 个全局回调、类和常量。未检查取对象及设值状态，恒返成功。需核对失败后的栈、重复初始化及类引用释放。 |
| composition | [Resource::slot8](composition/model.cpp#L4709) | 0xfe60 | 通过 | 按 (x, −y, 0) 的偏移增量更新四个顶点，缺状态时返回失败。第三个浮点参数属于虚表签名。 |
| fileparser_sq | [registerCsv](fileparser_sq/register.cpp#L29) | 0x51ec0 | 待审 | 注册 11 个方法并持有类对象。已统一 registerRows 声明，仍需核实建类、取对象和注册失败后的清栈及释放责任。 |
| fileparser_sq | [releaseIndex](fileparser_sq/rowlife.cpp#L55) | 0x540d0 | 通过 | 对照 getindex.cpp 的新建、增引用及释放钩子。钩子对非空上下文先释放 owner 再删除索引，依赖每个上下文只回收一次。 |
| gameobject | [initializeObjectBindings](gameobject/model.cpp#L2026) | 0x3f70 | 退回 | 已统一 newSlot。根表和常量表各增加一万次引用，未解释引用如何回收。还需说明三次线程创建失败时如何处理。 |
| gameobject | [GameObjectAPI::detach](gameobject/model.cpp#L799) | 0x1be0 | 退回 | 重接兄弟链后清空 parent，又在普通路径上检查 parent。Step 双字段始终同值。需解释回溯分支，并证明 remove 删除节点前子节点已脱离。 |
| graphics_dx11 | [ResourcePair constructor](graphics_dx11/model.cpp#L1093) | 0x6550 | 退回 | 构造中持有着色器并增加分配计数，后续分配抛异常时缺少回滚。另需解释清零后再检查的常量缓冲长度。 |
| graphics_dx11 | [Buffer deleting destructor](graphics_dx11/model.cpp#L192) | 0x5df0 | 退回 | 删除入口经析构调用 clearData。第 177 行起释放 data 后保留原地址，需证明再次清理前已替换或失效。resize 仍属待定函数。 |
| input | [registerScript](input/bindings.hpp#L34) | 0x3e30 | 待审 | 根 VM 注册 15 个闭包和 207 个键码常量。与后续初始化的判空处理不同，需确认根 VM 可用性及注册失败时的栈规则。 |
| input | [XInput::keyState](input/model.cpp#L996) | 0x3a80 | 待审 | 键码 16 在 pressed 读第 12 位，在 keyState 读第 15 位，位号从零开始。InputMapper 会连用两者，先核实是否存在两套映射。 |
| lang_cgs | [Lexical::reset](lang_cgs/model.cpp#L1247) | 0x66f0 | 待审 | 二次分配失败可留下有效游标和空位置表。独立读码建议退回，整合复核发现此分支已返回失败，须查调用者是否继续 consume。 |
| lang_cgs | [VM::query](lang_cgs/model.cpp#L307) | 0x8b10 | 通过 | 检查输出地址和完整接口标识，只在成功时写回并增引用。调用者负责释放。 |
| lang_squirrel3.1 | [sq_fn_074c0](lang_squirrel3.1/push.cpp#L58) | 0x74c0 | 待审 | 在分配的存储上构造表，再以临时引用压栈。需确认分配失败及构造抛异常时的存储归属。 |
| lang_squirrel3.1 | [sq_fn_0d290](lang_squirrel3.1/model.cpp#L271) | 0xd290 | 通过 | 直接转交无符号分配长度，不改变单位和返回地址。该判断只覆盖转发函数。 |
| liquid | [registerScript](liquid/bindings.hpp#L60) | 0x40b0 | 待审 | 向借用的根 VM 注册 14 个闭包，恒返成功。需确认注册失败清栈、闭包注销和宿主生命周期。 |
| liquid | [setActiveAreaCallback](liquid/bindings.hpp#L236) | 0x5010 | 退回 | 只检查参数个数。四次 getFloat 均可能失败且不写回，随后转换局部值。还要核对写入与工作线程读取的同步约束。 |
| plang | [Instance::render](plang/commands.cpp#L759) | 0x4f10 | 退回 | 锁内消费绘制快照。第 805 行起忽略背景纹理查询失败，随后无条件释放结果。需查实例最后一次释放是否会在持锁时进入析构。 |
| plang | [goSub](plang/commands.cpp#L1729) | 0xada0 | 退回 | 读取第二个参数失败时 name 未初始化，仍作为目标名交给命令数组。需确认参数类型校验及数组与借用字符串的使用期限。 |
| random | [bind script](random/script.cpp#L62) | 0x1960 | 待审 | 注册构造器、类方法和常量后保留 scriptClass，需核实失败路径及重复注册时的配对释放。 |
| random | [operator delete](random/lifecycle.cpp#L71) | 0x1340 | 通过 | 按当前分配器选择 deallocate 或 free。对象生存期必须落在同一分配器有效期内。 |
| regex | [RegexAPI::match](regex/core.cpp#L16) | 0x1d50 | 待审 | 字符串和正则对象按作用域释放。调用者 matchCallback 忽略取串状态，需查空指针输入和无效模式抛异常时的 VM 边界。 |
| regex | [RegexAPI::query](regex/model.cpp#L53) | 0x1ca0 | 通过 | 核对输出和接口标识，成功时交付自身并增引用，失败不交付对象。 |
| system | [SystemAPI::findFile](system/core.cpp#L113) | 0x1e50 | 退回 | 过滤表达式的临时缓冲未释放，构造正则抛异常时缺少回滚。索引名复制进定长数组前还需核对长度约束。 |
| system | [getFileAttributesCallback](system/model.cpp#L625) | 0xa7c0 | 退回 | 参数个数正确仍可能取串失败，path 保持为空。core.cpp 的 fileAttributes 第 258 行起直接用它构造字符串，需证明上游已排除这条路径。 |
| tilemap | [writeChip](tilemap/bindings.hpp#L424) | 0x5170 | 退回 | 四处边界属性读改写忽略 getBounds 失败。resource.cpp 第 77 行起在芯片缺失时直接返回，未写出参。另查键名长度及资源寿命。 |
| tilemap | [Layer::m9](tilemap/model.cpp#L366) | 0x4410 | 通过 | 只更新两个偏移字段，第三个参数随虚表保留。update 使用偏移时的数值范围另验。 |
| transcoder_icu | [convert](transcoder_icu/model.cpp#L144) | 0x16e0 | 待审 | 跳过 UTF-8 字节序标记后未调整显式长度。已查到的 composition 两处调用均传 −1，仍需核实短输入和正长度调用约定。 |
| transcoder_icu | [TranscoderAPI::query](transcoder_icu/model.cpp#L35) | 0x14b0 | 通过 | 检查输出地址和接口标识。成功返回同一对象并增加一个引用，失败不写出参。 |

## 未合入的对照实验

每次只改变一项，按原标准比较整个模块。下表长度单位为字节。差异只说明改法在现有配置下无法保持匹配，不能作为现有源码正确的证明。

| 改法 | 观察结果 |
| --- | --- |
| 合并 detach 中的两个遍历值和 lambda | 291 → 281 |
| clearData 释放后清空指针 | clearData 103 → 102，删除析构 201 → 211，异常节也改变 |
| 初始化 setActiveAreaCallback 的四个输出 | 238 → 266 |
| goSub 将 name 初始化为空 | 469 → 476 |
| goSub 直接使用 instance 和 name | 共享异常节校验拒绝，保留原始错误 |
| writeChip 在四处 getBounds 失败后提前返回 | 3,424 → 3,408 |
| convert 跳过标记前检查短输入，并扣减显式长度 | 412 → 441 |

## 验证范围与恢复条件

- 双重复编覆盖 3,177 条原登记结果，其中插件函数 1,192 个。另核对 328 条异常节记录。七个模块的 36 个待定项另行比对，未转入通过数。未改动编译参数、比较器、登记范围或重定位标准。
- 四个已有链接流程的受影响模块均独立链接两次。完整代码节分别为 gameobject 81,880、regex 109,222、system 145,958、plang 110,359 字节，全部一致。前三个严格映像检查通过。plang 仍有 347 字节着色器差异，严格检查失败。没有验证插件磁盘原件，也没有加载或运行候选。
- 优先查脚本注册与参数校验能否保证调用条件，再查资源生命周期和异常回滚，最后处理控制流简化与长度约定。新证据须落到具体函数。若修正改变字节，保留实验记录，继续查类型、编译条件及原始语义。不得以初始化、强转或屏障掩盖未解问题。
- 本地证据在 `work/matching/reviews/stage4-20261228/`。`sample.tsv` 记录源文件摘要、读码分组及构建目录。`sample.py` 校验名单，`verify.py` 复核当前源码与保存的双编报告。测试通过只说明工具回归检查通过。工具链身份仍未确定。
