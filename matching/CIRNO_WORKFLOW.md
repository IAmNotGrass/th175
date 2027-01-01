# Cirno Labs 的匹配工程与 th175 的取舍

核对日期为 2026-12-28。下列链接固定到调研时的版本。只研究工程组织、工具行为和公开规范。没有引入对方的游戏源码、结构布局或工具代码。

## 哪些做法能帮助还原可读的 C++

| 观察到的做法 | th175 的处理 |
| --- | --- |
| [th06 的工具链考证](https://github.com/Cirno-Labs/th06/blob/a91710acb572a1f556edf2278ed398cc81ff7f06/README.md#toolchain)区分游戏、CRT、DirectX 及导入库的对象来源。[th08 的配置](https://github.com/Cirno-Labs/th08/blob/a90b279730cef11a66feb90535948d2d7b091689/project.toml)还记录了 SDK 头文件中结构体大小的差异及库搜索顺序。 | 先记录对象和库的来源，并用结构大小与多种函数形态验证。不能把旧作的 MSVC 版本、/Od、/Gr 或 SDK 参数套给 AVS。当前本地复编配置和原工程身份继续分别记录。 |
| [th08 的构建入口](https://github.com/Cirno-Labs/th08/blob/a90b279730cef11a66feb90535948d2d7b091689/justfile)复用[共享命令](https://github.com/Cirno-Labs/decomp-tools/blob/e9a0d190f742b2e47507ebe30ea00151fa9d06f0/common.just)，项目配置与共用工具分开维护。 | 沿用现有 module.toml、symbols.csv、linked/link.toml。新入口据此生成范围，共享服务清单只描述接口，不维护第二套编译参数。 |
| [th08 的布局核对](https://github.com/Cirno-Labs/th08/blob/a90b279730cef11a66feb90535948d2d7b091689/scripts/check_exe_layout.py)用重定位与引用指令核验链接图未直接列出的局部静态量。[独立构建记录](https://github.com/Cirno-Labs/th08/blob/a90b279730cef11a66feb90535948d2d7b091689/docs/exe-parity.md)区分对象、布局及完整文件。 | 类型与布局需要提供方和使用方的独立证据。新增 x86 偏移和类型断言。已有完整函数、重定位、异常节、独立链接与严格映像检查照常执行。对历史映像的结论不能外推到磁盘原件。 |
| [th08 的链表头文件](https://github.com/Cirno-Labs/th08/blob/a90b279730cef11a66feb90535948d2d7b091689/src/chain.h)把回调、优先级、所有权、节点生命周期和大小约束放在一起。[实现](https://github.com/Cirno-Labs/th08/blob/a90b279730cef11a66feb90535948d2d7b091689/src/chain.cpp)围绕增删、执行和释放组织。[文件类](https://github.com/Cirno-Labs/th08/blob/a90b279730cef11a66feb90535948d2d7b091689/src/file.cpp)将打开、关闭和读写放在同一处。 | 用创建、使用、销毁路径划分工作。公共头写清调用者需要知道的约定。布局证据和特殊编译条件另存。已有对象边界影响链接时先做隔离对照，不为文件名好看直接拆分。 |
| [th06 的随机数实现](https://github.com/Cirno-Labs/th06/blob/a91710acb572a1f556edf2278ed398cc81ff7f06/src/rng.cpp)采用短小的成员方法和明确的整数宽度。[th08 仍有按地址命名的源文件](https://github.com/Cirno-Labs/th08/blob/a90b279730cef11a66feb90535948d2d7b091689/src/unsorted4418c0.cpp)，链表实现也保留分配边界的转换。 | 尚无证据的名字可以暂留。读码人要能解释转换的来源、目标类型和使用期限。不要靠换一种强转语法或把转换藏进宏来通过复审。 |

## 工具的边界

[共享比较器](https://github.com/Cirno-Labs/decomp-tools/blob/e9a0d190f742b2e47507ebe30ea00151fa9d06f0/compare.py)在普通函数比较时解析已知目标，对部分未确定的地址做掩码。能定位的数据另核对内容。超出登记长度的特定尾部填充可以剔除。[th08 最终文件检查](https://github.com/Cirno-Labs/th08/blob/a90b279730cef11a66feb90535948d2d7b091689/docs/exe-parity.md)则比较长度和所有字节。这两种检查的范围不同。th175 仍按既有完整范围判定，不引入掩码、裁尾、回填原件或加载候选的步骤。

[变体实验工具](https://github.com/Cirno-Labs/decomp-tools/blob/e9a0d190f742b2e47507ebe30ea00151fa9d06f0/README.md#the-permuter)保留候选差异，并考虑同文件中其他函数的退步。我们只借鉴隔离实验与追踪连带变化的方式。候选保留在本地工作目录，写明改变的因素和预期影响。匹配成功仍须解释类型与语义。第四步的 newSlot 已证明两种返回声明可能产生相同代码。

## AI 任务如何分配

[OpenTouhou 的代理规范](https://github.com/Cirno-Labs/opentouhou/blob/88d07f20923a8ffbc69b7c91b384de063583552e/AGENTS.md)要求先写设计，统一公共接口，按区域工作，并依次启动实现者。[贡献规范](https://github.com/Cirno-Labs/opentouhou/blob/88d07f20923a8ffbc69b7c91b384de063583552e/CONTRIBUTING.md)还规定类型归属、成对的生命周期操作及模块依赖。这些是移植仓库的明文要求。没有证据说明 th06 与 th08 的每次匹配也按同样方式组织。

th175 采用同一接口同一时间只有一个写入者的规则。允许独立的只读分析与验证并行。跨模块的字段、错误约定和布局先由整合人核对，再决定是否适合共享 C++ 头。维护一份核准的接口依据，保留有证据支持的不同 VM 指针类型。具体操作见[源码复审流程](SOURCE_REVIEW.md)。
