# 从公开工作分支恢复 AVS 验收工作

## 当前唯一恢复入口（2027-01-01，北京时间）

- **公开规范源码：** [固定 source manifest](public_source_manifest.json) 对应源码提交 [b10703a2](https://github.com/IAmNotGrass/th175/commit/b10703a2f2e9e62a0e13e307e81e1fd61148930a)，当前为 **220 个公开 C/C++/Python 路径**；不是下文两份旧的 214/217 文件基线。
- **当前阶段：** [原固定抽样处置](review-candidates/round5/CURRENT_DISPOSITION.md) 为 20/20 已闭项（含 D08），现继续 [实际字节匹配扩展](MATCHING_EXPANSION.md)：新增 1 条完整 literal、16 字节，新增完整函数 0。固定抽样、匹配扩展、完整映像、原版安全分别评价。
- **恢复与验收：** 先对固定公开路径逐文件验证 Git blob；历史静态复验另需授权本地原件、所需登记、完整依赖及固定工具链。适用的 random / FileParser 本地依赖增量见下文对应章节，最新 Graphics 独立接口常量的登记恢复见本页末节。保持旧待定失败，禁止上传私有输入或执行目标。

当前清单的源文件恢复命令（在新的隔离目录执行，不覆盖原工作区）：

```sh
python3 -IB matching/prepare_local_overlay.py --local-root LOCAL_REPO \
  --public-root PUBLIC_SPARSE_REPO --manifest matching/public_source_manifest.json \
  --destination NEW_ABSENT_DIRECTORY --expected-count 220
```

以下各节是历次验收和恢复凭据，按当时源码状态保留；旧项目数、旧命令和未结论不得覆盖以上当前入口。它们仍可用于重放指定历史快照和核对负证据。

已独立验证两个层面：

- 从公开提交 de95760 完全重新取得合成测试所需 12 个文件，按 Git tree 核对每个文件摘要和长度，不使用原项目配置，在临时目录分别执行以下五组命令，61/61 通过；临时目录已清理。
- 从公开提交 48954f9 重新取得核心工具的 19 个 Python 依赖文件，在无私有配置及模块目录的新临时环境中，以下两个 CLI 均可正常显示帮助并退出 0。证明工具源代码及启动依赖可恢复，不等于可执行历史映像验收。

```sh
for test in test_source_review.py test_project.py test_evidence.py test_linked_pe.py test_pe_abi.py; do
  python3 -IB -m unittest discover -s matching -p "$test" -v || exit 1
done
python3 -IB matching/smoke.py
python3 -IB matching/functions.py --help
python3 -IB matching/link_avs.py --help
```

公开 GitHub CI 的上述五组单元测试和自写样本 smoke 已成功运行。独立临时云环境缺 Clang，故没有在那里重复执行 smoke，不将合成样本当作游戏验收。

## 历史凭据：D08 静态复验示例（当时的待审状态）

必须由授权环境另行提供：原件及已固定历史映像、模块和链接登记配置（函数/CRT/ABI/映像范围和构建参数）、相应历史编译与链接工具链、独立新目录以及私有完整构建报告。公开仓库刻意不包含这些私有输入和工具二进制。不要上传原始材料或把缺失配置替换成虚构数据。工作流启动与合成 CI 不依赖私有配置。

在所有实际输入齐备且身份经过核对时，按现有工作流执行：

```sh
python3 -IB matching/workflow.py plan input
python3 -IB matching/functions.py --module input --out <fresh-dir-1>
python3 -IB matching/functions.py --module input --out <fresh-dir-2>
python3 -IB matching/workflow.py review input <fresh-dir-1> <fresh-dir-2>
python3 -IB matching/link_avs.py --module input build --out <fresh-link-1>
python3 -I matching/link_avs.py --module input compare <fresh-link-1>/input.avs
python3 -IB matching/link_avs.py --module input build --out <fresh-link-2>
python3 -I matching/link_avs.py --module input compare <fresh-link-2>/input.avs
```

同样分别执行原基线及候选，不使用旧产物冒充独立构建；生成产物只静态比较，不加载或运行。D08 已实际验证每组 73 个插件函数、421 条结果、4 条异常节全部通过；四次链接构建成功，完整代码节匹配，布局及 ABI 保持。历史严格全映像比较四次仍失败，差异类别一致；基线与候选生成物交叉 .text/.data/.rsrc/.reloc 全一致，.rdata 只有调试时间戳/PDB GUID 19–20 字节差异。保留原失败，不重新定义通过。在本次历史凭据生成时，D08 数字键映射仍待审，新增匹配覆盖率为零；D08 后续已闭项，见顶部处置。详细分项见技术债台账。

## D15 已接受共享随机绑定的本地配置增量

本分支的 random 两份脚本现共用 `matching/random/script_registration.hpp`；通用链接工具已登记其模块级路径路由。恢复历史构建时，授权本地的 `matching/random/module.toml` 的 `[ltcg]` 头文件列表（`headers`）及本地独立链接清单 `matching/random/linked/link.toml` 的 `inputs` 各应登记该文件名一次。只增这项，其他本地字段原样保持；实际固定原件、配置和工具链不进入公共分支。它是正常的新增编译依赖，不接受复用未登记的原产物。若未做配置增量，历史函数构建/独立链接不具备完整依赖证据，不得标为通过。

共享前后各两次实际函数复验共保留 23 个插件函数、35 条登记；各两次独立链接项目比较均通过，原 raw 全节标志仍 false；跨生成物非调试区完全相同。另一 alias 方案也实际通过但未采用，两个候选不能叠加。恢复命令见通用独立函数与链接流程。

## 历史凭据：已登记待定项整范围回归核对

原阶段四流程明确要求单列 `--include-pending` 与已有失败，不能只比较默认范围。主审固定原始工作树基线和当前公开规范源，在同一授权环境分别独立编译两次（五个模块共二十次），完整保留原登记及异常节，不缩小范围。

| 模块 | 已通过插件函数 | 全登记数 | 异常节记录 | 仍失败的待定普通项 | 仍失败的异常节 |
| --- | ---: | ---: | ---: | ---: | ---: |
| audio_xa2 | 34 | 48 | 0 | 3 | 0 |
| composition | 349 | 818 | 74 | 9 | 2 |
| graphics_dx11 | 109 | 166 | 42 | 4 | 1 |
| lang_cgs | 66 | 164 | 16 | 5 | 0 |
| liquid | 50 | 134 | 18 | 3 | 0 |

五个模块的两次原始与两次当前构建均返回 1，因为仍存在预期内的待定失败，不报通过。每模块两份原始、两份当前及原始与当前之间的完整普通结果对象数组及异常节结果对象数组逐项相等（包括现有不匹配的大小、差异、重定位记录与各自摘要）。没有新增差异，也没有将待定项计作通过；未重新独立解释其语义或增加历史覆盖。其余已接受当前源码的函数登记模块没有额外待定普通或异常记录；独立链接-only 的 DynamicTexture 仍单列。

## 历史凭据：当时规范源码的原工作流复审记录

主审在隔离授权环境重新恢复当前公开规范源及实际本地所需配置（包括 random 新头文件登记），执行了原项目 `python3 -IB matching/script_abi.py check`，退出 0；随后使用原 `workflow.py review` 入口逐模块核对当前规范源与两个独立实际默认范围的构建报告。十二个有函数登记的已清理模块均退出 0，且每次都重新核对了 35 个跨模块脚本字段：

| 模块 | 插件函数 | 登记结果 | 异常节 |
| --- | ---: | ---: | ---: |
| audio_xa2 | 34 | 45 | 0 |
| composition | 349 | 809 | 66 |
| gameobject | 71 | 105 | 16 |
| random | 23 | 35 | 0 |
| fileparser_sq | 28 | 88 | 0 |
| input | 73 | 421 | 4 |
| plang | 78 | 315 | 56 |
| lang_cgs | 66 | 159 | 16 |
| graphics_dx11 | 109 | 162 | 40 |
| liquid | 50 | 131 | 18 |
| system | 46 | 318 | 42 |
| tilemap | 105 | 136 | 8 |
| **合计** | **1,032** | **2,724** | **266** |

前八个使用本轮两个新建且与当前规范源身份一致的实际报告，后四个另做八次完整默认范围的新构建，全部退出 0。已有待定项和独立链接结论前文单列；DynamicTexture 只使用两个独立链接路径，无函数登记入口。命令输出的是“源码待审”工作卡而不是自动源码结案，特别是当时 20 项核心技术债仍未完成（后续已全部闭项，见顶部处置）；不将临时报告、私有配置、原始映像或工具上传。

## 历史凭据：214 文件清单的逐文件恢复核验

当时的 `matching/public_source_manifest.json` 固定了公开源基线的 214 个 C/C++/Python 工具与源码 Git blob（不包括候选目录和任何私有配置）。`prepare_local_overlay.py` 只从该公共白名单挑选精确匹配的已授权本地源，否则读取指定的公开副本；先核验全部摘要，再在新目录逐文件写入并独立复查。不会下载、修改原始目录或复制白名单外文件。

仅重放该旧固定清单时的命令（不是顶部当前清单）：

```
python3 -IB matching/prepare_local_overlay.py --local-root LOCAL_REPO \
  --public-root PUBLIC_SPARSE_REPO --manifest matching/public_source_manifest.json \
  --destination NEW_ABSENT_DIRECTORY --expected-count 214
```

输出只包括清单源文件，不包含 module/project/link/TOML 配置，没有原始目标、工具链或私有报告。历史静态工作需要授权环境单独提供必要的本地配置和依赖；随机模块新增 header 的两个本地登记项仍按前文恢复。禁止把它们上传。未来接受源码后应重新固定源清单，而不是使用旧摘要掩盖差异。主审独立复跑 16 项纯合成测试通过，包括不接受错误摘要、私有类型路径、符号链接、路径越界、已存在目的路径等条件。该工具不能在输入路径被另一进程恶意并发替换时提供隔离保证，使用时保持源目录稳定。

## 历史凭据：214 文件精确恢复与受影响头文件补验

主审从固定公开清单实际恢复完整 214 个源码及工具文件：授权本地已有 186 个 Git blob 完全一致，其余 28 个只从公开固定源码取得。输出的每个公开源文件均重新核对 Git blob。此前 12 模块整体验收的临时源码有三份公开头文件未逐文件固定：CSV 的 csv_api.hpp、Input 的 devices.hpp、TileMap 的 types.hpp。前两份是说明更新，后一份含已接受查找实现，不能仅以先前总体结果掩盖这点。

本轮已用完整固定公开树单独补齐这三组历史验收。各模块原始源码和固定当前公开源码各两次新函数构建及原 workflow review 均通过，所有普通、映射及异常节结果数组四份逐项相等。三组各保持原有 28/88/0、73/421/4、105/136/8，未新增匹配。Input 和 TileMap 各有原始与公开规范两次独立链接，原项目比较分别保持 Input 4 次 exit 1、TileMap 4 次 exit 0；两者原加载 .text/.rsrc/.reloc、布局与 ABI 数据保持，raw 全节仍 false。六种生成物配对每模块都只有 .rdata 19–20 个调试时间戳/GUID 字节差异，非调试区无新增差异。最终整个固定公开源码的跨模块声明检查再次退出 0。

公开恢复工具的 16 项合成回归 CI 也已完成，运行 53107791673，成功。完整源树和临时历史验证仍不需要上传任何私有配置、工具链、报告或原件。

## FileParser 类型定义一致化

getindex、rowget、rowlife 三个编译单元共享同一 owner 指针及 IndexRef，但此前分别定义了同名且成员声明不一致的 FileInstance，构成跨翻译单元的类型不一致。选用已经存在的完整声明作为共享 `index_ref.hpp`，三个构造、访问、释放调用逻辑和所有权策略不改，ABI 约束明确。

候选与源基线分别有 Windows x86 Clang 的三组源码 LLVM IR 对照，六次编译通过并各对逐字一致；主审独立运行 x86 类型/布局静态断言通过。实际历史 MSVC debug 函数候选独立两次均 28 个插件函数、88 条登记、0 异常节全部通过，原 workflow review 0；当前规范基线与两份候选全部普通结果对象数组精确相等。此模块无独立整映像清单，不可申报该层验收。已合入真实类型修正；当时 D02 类注册/VM 引用等其余核心语义仍待审，未新增匹配率。D02 后续已闭项，见顶部处置。

实际历史构建须在本地授权 `fileparser_sq/module.toml` 的 `[debug_headers]` 中为 getindex、rowget、rowlife 每个单元各增加一次 `index_ref.hpp` 依赖；保持已有私有配置的其余字段，不上传完整配置。

## 复审证据进一步绑定完整编译输入

工具之前分别核对源文件摘要，但没有重新核对编译端主源合并摘要与已配置源的顺序；标准库翻译单元只核对存在，不明确核对指定文件名；未注册 roots 的旧构建路径必需接口头的记录也需明确强制。新增约束独立按现有构建驱动规则重新核对三者，并拒绝重复输入；未修改历史比较器、匹配范围或任何生产源码。

主审独立复跑全部 42 项纯合成工具回归通过。对授权环境实际历史编译报告也进行了独立兼容验证：共 17 个函数登记模块，两份真实默认源码报告均通过新工具（包括常规 MSVC、LTCG roots、legacy support、debug 分单元以及独立 Clang 驱动）。其中 font_ft 首次因隔离目录缺工具链未建立报告；补齐现有授权固定工具后两次实际 15/16/0 通过，新门禁接受报告。所有其它模块实际双编亦通过。工具退出 0 只证明报告与已登记完整来源对应，不新增历史覆盖率，也不表示待定失败或 20 项核心源码已通过。

当时公开固定源清单更新至提交 e7be50c4，共 217 个公开 C/C++/Python 源与工具文件，涵盖后续类型、VSpace、接口说明及门禁工具修正。此前 214 文件检查保留为旧固定基线实测结果；仅重放该次历史基线时使用对应旧清单和 `--expected-count 217`，不复用旧清单掩盖更新；当前入口见顶部。
## CSV 实例接口类型一致化（第二项）

此前不同编译单元的三个同名 Csv 类型定义具有不一致的 slot 声明和成员形状。新的公共 csv_instance.hpp 从原有实际公开调用汇总已知 get/set、行列、单元格 mutation 和 retain/release 形状；未查明的 slot 仍保持占位，不编造接口。只统一类型，不变更原调用路径、释放或所有权。

独立源级 Windows x86 LLVM IR 检查覆盖五个受影响翻译单元，10/10 实际编译通过，前后各单元文本 IR 完全一致；主审独立 x86 类型签名与布局断言通过。候选实际历史 MSVC 两次 28 个插件函数、88 条登记结果全通过，原 workflow review 0；两份候选和此前已验的当前规范基线完整结果对象数组精确一致。无独立整映像入口。此真实维护性修正不增加匹配覆盖。

在授权本地 fileparser_sq 编译登记中为 mutations、lifetime 加 csv_instance.hpp；在原已有 csv_api.hpp 的 rowreg、readcell、register 单元中追加同一依赖。已接受第一项 index_ref.hpp 的登记保持不变。不上传完整实际本地配置。

## FileParser 共享脚本服务视图：第三项类型一致化

getindex 与 rowget 使用同一个公开 C 链接变量 fileScript，却此前定义了两个不一致的同名 ScriptApi 类型。现在抽出独立的 FileIndexScriptApi 共享 ABI 视图，只汇总两个调用者实际用到、已有证据支持的槽；不强行合并其它别名指针与不同宿主类型表示。同步更新公开 `script_abi.toml` 中对应视图位置和类型，因此跨模块 ABI 检查仍明确核对新头。

独立 Windows x86 Clang 两个编译单元 `-O1/-O2` LLVM IR 前后完全相同；未经优化的名义结构 IR 变化但 `-O0` x86 汇编相同。主审核对新 view 大小、12 个槽位偏移和实际调用签名的静态断言通过。两次真实历史 MSVC 默认 28 个插件函数、88 条登记结果全部通过，原 workflow review 0、两份实际候选与当前规范基线完整结果数组相等。其它 ScriptApi 不同视图仍需证据后再处理，不称所有 ODR 问题已解决，不新增历史匹配范围。

授权本地的 debug_headers 中 getindex 与 rowget 在已有 index_ref.hpp 基础上各追加 file_index_script.hpp。恢复历史源时同时采用该提交中已公开的 `matching/script_abi.toml`（这是公开接口清单，不是私有 project/module/link 配置）；源限定白名单仍不复制任何 TOML，原本地私有配置保持分离。

## 待定比较中的原失败不得被改写

真实函数比较记录现加明确的选择标记（默认、含待定或已有 CRT 选项），不改变任何原比较范围与生产编译条件。新增独立只读诊断入口，不放宽严格默认源码复审、不将含待定失败转换为通过。要求两个独立已校验默认报告以及两个独立含待定报告，核对来源/对象/构建、完整普通/映射/异常节、多份报告一致性以及原通过项是否有回归。新相同结果也仍需独立源码复审。

```
python3 -IB matching/workflow.py pending MODULE DEFAULT1 DEFAULT2 PENDING1 PENDING2
```

主审实际复跑 59 项公开合成门禁/CLI 测试通过，并在授权本地从公开当前源真实独立双编默认、双编含待定共八个模块。VSpace、Composition、Graphics、Squirrel、Audio、Liquid、CGS 七个诊断均正确保留原失败，退出 1、无原通过项回归，分别显示 2、9、4、6、3、3、5 个普通待定失败；另显示已登记失败异常节。Random 无待定失败，诊断记录退出 0、没有原通过项回归，但依旧是诊断而非源码批准。四份报告及 private source/config/toolchain 只留授权临时环境，不上传。实际历史静态证据范围不增加。


## 历史凭据：原二十项结案与此后固定源刷新

原定 20/20 固定抽样已全部通过；含原版风险的独立安全清单保留。当时公开固定源清单固定至 ca347f31，含 220 个 C/C++/Python 文件；已逐文件核对公共 Git tree。后续恢复使用 `--expected-count 220`，保留前文旧基线记录；尚未从新 220 清单重复整个全模块静态构建。新增 Composition 附加三条声明修正亦已完成实际独立复验。此时还未增加历史字节匹配率；进入下一阶段仅按实际结果增长。


FrameSet 既有序列化记录类型在两次实际默认比较与两次含待定比较全部保留原结果（新匹配仍为 0）。固定公开源码清单因此刷新到 588fe3a8，仍含 220 个源/工具文件。其余恢复与 No-private 约束不变。

图形着色器 Buffer 状态类型澄清已由两份默认及两份含待定历史报告复验，原记录逐项相同，新增匹配为 0。固定公开清单更新为 1a06ad36 的 220 文件，源代码与工具均按清单恢复；其余恢复约束不变。

本次首次接受额外完整 literal：GraphicsDX11 的 setPixelResourcePairInterfaceId 是已核实的独立原接口常量对象，源声明与现有公开同值接口分别保留。授权本机需单独恢复实际已核实的 16 字节 literal 登记（使用现有未登记普通 setter 已证明的引用目标及公开接口值进行唯一性核对；不可错误地复用已有同值对象的登记，也不在公开仓库写原地址或私有配置）。实际双默认 109/163/40，双含待定 109/167/42，原全部普通/异常记录逐项等同，新增 literal 四份精确；未改变函数通过数。固定公开源码清单更新到 f8e0d34d，仍含 220 路径。该未匹配 setter 完整候选及测试单独保存，不属于恢复清单。


Sprite 四角备份类型已实际独立双默认及双含待定复验，原范围逐项相同，未增加匹配；固定公开源码清单更新到 b10703a2，仍是 220 路径。TimeLine 关键帧删除、Sprite 裁剪完整函数均保留为独立待定候选，不进规范。前期 16 字节独立 literal 的本地恢复已实际双编再校验，仍是唯一新增已通过字节范围。
