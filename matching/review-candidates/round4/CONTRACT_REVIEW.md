# 第四轮：接口契约复审（静态证据）

这不是新增匹配率报告。已匹配历史源码中的危险前提、未知真实调用契约以及不自然重构是三个不同问题。可独立验证的同义源码改造仍须保留历史函数和既有整映像证据；行为修改默认仅放在可选安全候选中。仅抽查源码与原登记，不执行游戏或真实插件。尤其不可将测试 mock 的策略当作原程序的契约。

## Squirrel 宿主接口（交叉证据）

- `lang_squirrel3.1/model.cpp` 的 SquirrelAPI 构造把 vmHandle 置零；setState 直接存储传入值，getState 只是取值，无保活或非零保证。多个消费者的 rootVm/getVm 对应这个服务虚槽。同一源的 `sq_fn_093b0` pushRoot 使用 VM 内根对象，不能由服务实例非空推出 VM 非空。
- `getTop` 返回相对 base 的深度；`setTop` 会减少现有元素或补 null，而不是复制或恢复已被覆盖的栈值。可见 `setSlot` 赋值失败直接返回 -1，成功才弹两项。完整 newSlot/assignSlot 实现尚未在正常源中确认，不能假定失败与成功一样弹栈。GameObject overload/notify 与 VSpace 的部分路径明确保存并恢复深度。
- `getObject` 的可见实现拷贝 Value 槽后返回 0，不隐含引用增加或类型/边界承诺；addRef 针对引用类型调用另外的登记 helper，helper 的实际完整契约尚缺失。SquirrelAPI COM 引用减少到零只删除服务实例；Shared VM 生命周期有另一条销毁路径，不能将 COM 释放等同于某个脚本 Value 的释放。
- `getFloat` 遇到不支持的类型返回 -1 且不修改输出；合法数值包含整型到 float 的转换。`getInteger` 同样存在不写输出的负返回。已记录的 `getString` 槽也有负返回且输出不写、字符串借用自 VM 的契约。负返回是否自动设置脚本 lastError 不可从所有这些 getter 一概推出。

## D01 / D02 / D03 / D07 / D11 / D15：注册与所有权

- composition：初始化注册之外，后续初始化发布尺寸、每帧交互也可访问取得的 root；只加注册函数空值判断不足以建立完整启动/帧状态契约。失败回滚与重复初始化持有未证实。
- fileparser_sq：初始化已有 registerBindings()<0 的失败日志；当前函数无 root 检查，宿主允许 root 为空。它调用外部 registerClass，另有 registerCsv 实现，但未证明源码身份一致；rowClass 与 indexClass 是否别名及持有/释放路径仍未证明。
- gameobject：初始化局部获取根与常量表的 Value 后弹出，每张存在大量显式 addRef；可见 teardown 没有直接配对相同计数。子 VM 创建后立即调用，尚无明确失败处理与子线程所有权证据。禁止凭直觉调整数量或关闭路径。
- input：后续 pad 初始化/refresh/interactive 已有 root 判空，注册只检查 service；同一现有失败码是合理的独立候选，但真实 root 延后就绪时旧绑定对象是否完整、部分注册是否需要撤回仍待证据。
- liquid：注册始终返回 0，初始化有负值日志分支；本模块精确失败码尚未证明。根生命周期及部分注册的落地政策待审。
- random：普通和 linked 脚本 bind 都有槽状态未传播和 class 引用持有。可见 teardown 只丢掉脚本服务 COM 引用，没有显式释放保留 Value；是否由 Shared VM 销毁接管仍未知。seedCallback 两份源码还共享这个问题：整数 getter 负返且不写输出，却继续用该值调用 seed。最小安全候选是负返时直接传播原值，不创造默认种子，也不声称错误文本行为已知。该候选不关闭 bind 的所有权契约。

## D04 / D09 / D12 / D13 / D14 / D16 / D20：真实调用风险

- D04 GameObject::addChild 用 detach 把整个现有子树移到另一位置；detach 不能无条件丢弃或重新挂接全部子节点。remove 的 terminate/释放路径可能在仍有子节点时删除对象；但原语义希望递归移除、保留孤立根还是拒绝移除，尚无结论。循环父链也是相邻风险，既不能把普通合法重挂接变成递归删除，也不能凭猜测改变原来的错误策略。
- D09 Lexical::reset 的第二分配失败可留下已分配 source/cursor 却无 positions；consume 写 positions。现有普通回调只检查 API 的编译返回，无法从完整缺失的 compile/compileFile 实现证明调用者会在 reset 失败后继续 consume，或保证清理/重试。不要把部分构造状态直接称为已知运行错误。
- D12 液体矩形回调只按参数数量筛查，四个 getter 的状态未传播；失败不写输出，而 worker 持锁执行 step 和读取矩形字段，写回是否由外部串行安排并无证明。需分别验证错误类型、合法整数/浮点、getter 部分失败、范围、线程同步与一致发布。没有完整锁与失败政策，不能直接改为新事务模型。
- D13 plang. textureId 对应 composition Sprite 与 graphics LargeResource 的相关查询接口。Sprite::query 在资源为空时可返回 E_FAIL 且不写输出；render 初始化 texture 为空、调用 query 后无条件绑定和 release。存在确切的跨模块不安全路径；成功输出的释放/借用契约与失败写入非空指针的政策需分别讨论。现有清理已会绑定空纹理；可选硬化应仅释放已成功取得且非空的引用，不擅自释放负返时写入的指针。
- D14 plang. goTo/goSub 的字符串本地未初始化，忽略 getter 负返，然后复制到命令参数，才检查 released。直接传播 getter 原错误状态是窄硬化方向。正确的 VM 字符串借用期限及 Script::goTo/goSub 是否同步消费临时参数数组仍未证明，不能借重构替代这一契约。
- D16 regex. 两个回调检查参数数目，但不检查两个 getString 状态，随后构造 std::string/std::regex；目前模型布尔 API 无清晰异常翻译政策。须区分正常无匹配、全匹配/子串搜索、无效正则、getter 失败和宿主 VM 如何接收异常；不默认把无效模式转为 false。
- D20 transcoder. measure 与 convert 在 BOM 处理和部分编码名称上不对称，两个可见 composition 调用都传长度 -1。该事实不能代表公共虚接口所有调用方；需区分终止模式、显式编码长度、目标容量、BOM 是否占结果长度及库错误码。短输入保护的既有候选已失去历史字节匹配；暂不用它改活动模型。

## D08：输入语义需外部调用者

InputMapper::pressed 同时使用按键状态过滤与 keyState；两条具体设备 keyState 用 31−key 的位映射而 pressed 使用直接物理映射。在可见脚本与交互读数路径主要调用 count/read 而非 pressed 方法。差异存在，并不是所有原游戏操作错误的证据。需补足外部分发调用约定和两种设备相同按键模板的可见契约，不直接把一个映射替代另一个。

## 验收边界

历史样本中已经匹配的函数，如 D03/D04/D13/D14 的对应函数，不能因发现危险旧行为就宣称反编译建模错误。之前仅初始化 goSub 的指针也已造成历史二进制差异。新保护是独立候选，未来只有原始行为、独立静态结果和用户目标三者明确时才决定接受，不改现有匹配标准。本记录所列风险均仍处于待审或退回；尚未列的 D05/D06/D10/D17/D18/D19 维持原台账状态。

### D02 静态身份补证（同轮）
现有固定的本地跳转/外部符号登记将 registerClass 和 registerRows 分别关联 registerCsv 和 registerRows 的函数实现；rowClass 与 indexClass 的已登记全局身份相同，CSV 释放钩子的登记目标为 releaseService。故前述函数/变量别名不再是主要阻碍，剩余问题是宿主 newClass/newSlot 失败状态和持有类对象的释放时机，而非猜测哪个源函数会被调用。不发布原始地址、配置或私有报告。

### D08 / D15 source-bound characterization

独立合成程序直接提取当前公开 XInput/DirectInput/InputMapper 数字方法和宿主转换函数、两个随机 seed 回调。主审重新编译并运行，512 个独立数字键位组合、26 个双位正对照、5 种合法种子值前后一致及 3 个不写输出的宿主类型/候选失败路径全部通过；旧 seed 的非法路径从未执行（避免未初始化读取），编译器确实在两个旧 seed 回调发出可能未初始化的告警。D08 的 26 个见证表明物理按下且 count 读取为 1 时 raw mapping 可另指一个位；不把它作为外部原程序应该使用哪个键映射的结论。D15 新的 status 防护不设置未证明的错误文本，实际历史复验待做。脚本为本目录 `test_d08_d15_contracts.py`，须给固定旧源和配对种子候选目录。
