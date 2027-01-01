# PE32 文件对照

首次参与 AVS 工作请先读[模块计划与验收](SOURCE_REVIEW.md)。[工程调研](CIRNO_WORKFLOW.md)记录外部参照、采用理由和排除项。

[random.avs](random/linked/README.md)、[keybuffer.avs](keybuffer/README.md)、[两个动态图形模块](graphics.md)、[steam_api](steam_api/README.md)、[gameobject](gameobject/linked/README.md)、[tilemap](tilemap/linked/README.md)、[regex](regex/linked/README.md)、[plang](plang/linked/README.md)、[system](system/linked/README.md)、[liquid](liquid/linked/README.md) 和 [input](input/linked/README.md) 共用[独立链接与虚拟布局检查](link_avs.py)，[早期函数比较](random/README.md)保留单独入口。下列 PE32 检查从仓库根执行。Python 入口是主入口，可选的 `justfile` 提供同名快捷命令。工具只读文件，不执行输入程序，不向 Steam 安装目录写入。生成本地报告时可重定向到已忽略的 `work/` 下。

| 命令 | 输入与结论 |
| --- | --- |
| `python3 -I matching/link_avs.py --module keybuffer build --out 新目录` | 用本地 MSVC、Wine 和 llvm-rc 独立链接。可将 keybuffer 换成 random、dynamictexture、dynamicshape、steam_api、gameobject、tilemap、regex、plang、system、liquid 或 input。input 和 system 另用 llvm-dlltool，分别处理三个和一个 DEF 文件 |
| `python3 -I matching/link_avs.py --module keybuffer compare 新目录/keybuffer.avs` | 只读比较历史映像与独立候选的代码和虚拟布局，磁盘文件另验 |
| `python3 -IB matching/functions.py --module gameobject --out 新目录` | [核对 gameobject 的函数、常量和虚表](gameobject/README.md)。全部登记项和八组异常节均通过，加 `--include-pending` 也应返回 0 |
| `python3 -IB matching/functions.py --module tilemap --out 新目录` | [核对 tilemap 的函数、常量和虚表](tilemap/README.md)。已登记项均通过，加 `--include-pending` 也应返回 0 |
| `python3 -IB matching/functions.py --module liquid --out 新目录` | [核对 liquid 的函数、常量、虚表与 TLS](liquid/README.md)。使用已有对象时，同目录需有本次链接的 `probe.map`。加 `--include-pending` 核对步进、粒子权重和命中测试，当前应返回 1 |
| `python3 -IB matching/link_avs.py --module liquid build --out 新目录` | [独立链接与完整比较](liquid/linked/README.md)。五节布局和接口一致，严格比较仍返回 1 |
| `python3 -IB matching/functions.py --module input --out 新目录` | [核对 input 的函数、常量、虚表和异常节](input/README.md)。三个导出、全部脚本回调、摇杆格式及 DirectInput::poll 均通过。包含 `--include-pending` 时也应返回 0 |
| `python3 -IB matching/functions.py --module vspace --out 新目录` | [核对 vspace 的全部脚本回调、部分几何方法、常量、虚表和异常节](vspace/README.md)。加 `--include-pending` 核对初始化与内部碰撞分派，当前应返回 1 |
| `python3 -IB matching/functions.py --module regex --out 新目录` | [核对 regex 的两个导出、脚本回调、正则匹配与搜索、标准库和异常节](regex/README.md) |
| `python3 -IB matching/functions.py --module lang_cgs --out 新目录` | [核对 lang_cgs 的导出、回调、词法分析器、标识符表、虚拟机调用帧、脚本错误记录和异常节](lang_cgs/README.md)。加 `--include-pending` 核对表达式入口与虚拟机析构等五个方法，当前应返回 1。复用对象时保留同目录的 `probe.map`，以复核复制函数的别名 |
| `python3 -IB matching/functions.py --module plang --out 新目录` | [核对 plang 的导出、脚本注册、回调、指令处理、消息显示、气泡解析、渲染、本地化表加载、虚表与异常节](plang/README.md) |
| `python3 -IB matching/link_avs.py --module plang build --out 新目录` | [独立链接与完整比较](plang/linked/README.md)。代码节、资源节与重定位节一致，着色器区仍有 347 字节差异，严格比较返回 1 |
| `python3 -IB matching/link_avs.py --module system build --out 新目录` | [独立链接与复验](system/linked/README.md)。用同一工具的 `compare` 子命令核对候选，严格映像检查应返回 0 |
| `python3 -IB matching/functions.py --module system --out 新目录` | [核对 system 的导出、脚本回调、文件查找、属性查询、迭代与清理、正则库、窗口方法和虚表](system/README.md) |
| `python3 -IB matching/functions.py --module transcoder_icu --out 新目录` | [核对转码器的 AVS 接口、ICU 字符串访问和已登记库函数](transcoder_icu/README.md)。加 `--include-pending` 时另查编码判断和五个内部函数，当前应返回 1 |
| `python3 -IB matching/functions.py --module font_ft --out 新目录` | [核对字体接口、引用计数、删除与状态读写](font_ft/README.md) |
| `python3 -IB matching/functions.py --module composition --out 新目录` | [核对六个导出、脚本注册、全部 21 个全局回调、22 个画布回调、画布与资源构造、角色精灵查询、精灵和文本框方法、脚本属性、虚表、时间线、帧指针、帧集、GIF 加载器与文件读取、名称表、缓存插入、资源读取及相应异常节](composition/README.md)。加 `--include-pending` 核对主接口构造、帧定位、帧集的两个方法、资源删除析构、内部资源初始化和三项 GIF 方法，当前应返回 1。复用对象时保留同目录的 `probe.map`，以复核复制函数的别名 |
| `python3 -IB matching/functions.py --module graphics_dx11 --out 新目录` | [核对释放和渲染导出、绘图槽、资源构造和绑定、容器、虚表与异常节](graphics_dx11/README.md) |
| `python3 -IB matching/functions.py --module audio_xa2 --out 新目录` | [核对释放和交互导出、音频资源与五张虚表](audio_xa2/README.md) |
| `python3 -IB matching/functions.py --module lang_squirrel3.1 --out 新目录` | [核对交互前导出、脚本服务、闭包、虚拟机栈、值相等判断、对象访问、Blob、文件流、分配器、运行库函数、两张虚表和八组 EH3](lang_squirrel3.1/README.md) |
| `python3 -IB matching/functions.py --module fileparser_sq --out 新目录` | [核对两个导出、CSV 和行索引回调、调试标志、RTTI 和增量链接跳板](fileparser_sq/README.md) |
| `python3 -IB matching/steam_imports.py --dll 文件 --sha256 摘要 --out 新目录` | 仅读取本机 DLL 的导出和版本信息，使用 llvm-dlltool 生成并验证名称导入库 |
| `python3 -IB matching/crt_registry.py verify --lib-dir work/matching/random-link-tools/lib --images work/modules-complete --out 新目录` | 按[冻结清单](crt/README.md)复验 21 份历史映像中的完整静态库函数 |
| `python3 -IB matching/crt_i386.py verify --out 新目录` | 重验基础清单的 PE 重定位，按[成员与入口证据](crt/README.md#i386-算术与字符串助手)核对 85 个完整函数 |
| `python3 -IB matching/crt_ucrt.py verify --out 新目录` | 复验前序结果及 `_strlen` 和 `_strncmp` 的 21 个入口 |
| `python3 -IB matching/crt_vcrt.py verify --out 新目录` | 复验前序结果及六个 VCRuntime 成员的 21 个入口和 83 处重定位 |
| `python3 -IB matching/crt_wide.py verify --out 新目录` | 复验前序结果及 `_wcsncmp` 的 17 个入口，输出 [144 项累计清单](crt/README.md#字符串与内存函数) |
| `python3 -IB matching/crt_ordinary.py verify --out 新目录` | 复验前序结果与普通代码节的 39 个入口，累计 183 项 |
| `python3 -IB matching/crt_comdat.py verify --out 新目录` | 核对具名调用、关联信息与 101 个完整 COMDAT，输出 [284 项累计清单](crt/README.md#普通代码节与-comdat) |
| `python3 -IB matching/crt_batch.py verify --root . --out 新目录` | 核对四组完整函数、入口与重定位，输出 [375 项累计清单](crt/README.md#内存函数与数值转换) |
| `python3 -IB matching/crt_numeric.py verify --root . --out 新目录` | 重放前序 375 项，核对数学库和窄字符格式解析，输出 [394 项累计清单](crt/README.md#数学库和窄字符格式解析) |
| `python3 -IB matching/crt_extended.py verify --root . --out 新目录` | 重放前序 394 项，核对浮点运算、文件读取和辅助方法，输出 [515 项累计清单](crt/README.md#浮点运算和文件读取) |
| `python3 -IB matching/ft_more.py verify --root . --crt 前序目录/crt-batch-cumulative.json --out 新目录` | 以上述 375 项清单核对地址排重，复验 [149 个 FreeType 函数及其入口](font_ft/README.md#第三方库复编)。与运行库分开统计 |
| `python3 -IB matching/ft_frontier.py verify --root . --crt 前序目录/crt-batch-cumulative.json --out 新目录` | 从同一份 375 项清单复验前两批及后续 52 项，共 [201 个完整函数](font_ft/README.md#第三方库复编) |
| `python3 -I matching/project.py verify` | 按 [project.toml](project.toml) 检查磁盘原件的长度和 SHA-256，可加 `--original 路径` |
| `python3 -I matching/project.py inventory` | 清点 `work/modules-complete/` 的映像，可加 `--directory 路径`。缺项、多项或重名均不通过 |
| `python3 -I matching/project.py compare a.exe b.exe` | 比较任意两份有效 i386 PE32。JSON 的 `unverified-pair` 表示来源未经核实 |
| `python3 -I matching/project.py check-exe build/game.exe` | 先校验原件，再比较独立候选。可加 `--original 路径`。拒绝同一个文件或其硬链接 |
| `python3 -I -m unittest discover -s matching -v` | 运行离线测试，不读取游戏。部分接口负例需 clang++ |
| `python3 -I matching/smoke.py` | 在三个临时目录编译自写的 [fixture.c](fixture.c)，重复构建应相同，常量变化应改变 .text。仅用于工具自检 |

比较命令退出码为 0 表示所请求的检查通过，1 表示有差异或清单不全，2 表示输入、参数或固定基准无效。报告的偏移量从零开始，JSON 数字用十进制，区域名称中的偏移用十六进制。文件级判断直接比较所有字节，包含头、节间空隙、对齐填充及尾部。节诊断按节表顺序和名称配对，只比较对应的原始数据范围，`same_layout` 另列布局。增加或重排节时以整文件结果为准。

文件相同无法证明它是通过编译得到的。验收时还要检查独立构建的输入、命令与产物来源。复制原件没有重建进度。编译样本用 Clang 23 和 GNU ld 2.47 在 Linux 上测试，要求 ld 支持 `i386pe`。样本关闭时间戳写入以控制自身构建条件。比较器不修改任何时间戳。

## 函数对照的链接条件

font_ft、audio_xa2 和 lang_squirrel3.1 使用[固定的 clang-cl](clang_probe.py) 生成 i386 COFF `model.obj`。[font_ft](font_ft/README.md) 使用本地隔离的 Clang 14.0.6 和五份固定依赖，拒绝驱动目录中的 .cfg。另两份模块仍使用系统 Clang 23.1.7 和两份固定依赖，禁用默认配置。编译前均核对驱动和依赖摘要，清除继承的编译参数。用 `--object` 复查时指定该对象。lang_squirrel3.1 还需同目录的 `allocator.obj`、`push.obj` 和 `class_release.obj`。配置中的 clang_units 按函数符号指定所属对象，所有对象共用一份地址表。fileparser_sq 使用 MSVC 调试配置生成 `model.obj` 和同目录的配套对象，另验本地调试标志和增量链接跳板。其余 AVS 函数模型以固定的 x86 MSVC 和链接器生成 `model.iobj`。普通检查和 `--include-pending` 使用同一组链接入口。未通过的函数可以作为调用目标，只有完整区间一致的函数计入通过数量。

- Clang 主源的 `clang_headers` 和各独立单元的 `headers` 分开列出本模块实际需要的头文件。编译时[检查名称及文件类型](local_headers.py)，只复制声明的本地头，并将实际输入的 SHA-256 记在每个对象的 `build.headers`。
- [Clang 异常节比较](clang_eh.py)仅支持 x86 EH3 的单清理，以及单清理外加末尾 `terminate` 的双状态形式。要求所有者的完整代码节包含清理代码，另核对 10 字节处理器、关联的完整 `.xdata`、重定位、`.sxdata` 索引和原映像 SafeSEH 表。原双状态形式要求 `terminate` 占最后 10 字节。显式登记 `terminate_stack = 8` 时，逐项核对两处栈框架、清理返回、标签间距、完整的 12 字节终止段和唯一的末尾调用重定位。拒绝未登记、归属不明、重叠、共享和含捕获块等不支持的情形。
- `ltcg.standard_library_unit` 指定单独使用标准库的 C++ 编译单元。编译前核对 `ltcg.tree_sha256` 固定的 include 和 ucrt 两棵头文件树，复制后复验。该单元与主模型分别启用 /GL，只有最终的 LTCG 对象参与函数和异常节比较。
- `ltcg.via_references` 指定经调用或数据引用保留的符号。链接器不对它们额外使用 `/INCLUDE`。比较器仍要求对应的完整节存在，并照常检查字节和重定位。
- i386 COFF 的已选节载荷及重定位表须在文件范围内，互不重叠，并避开文件头、节表、符号表和字符串表。
- `folded_functions` 指定同一地址的两个方法。每个方法必须有独立的完整 COMDAT，未重定位的字节和重定位清单必须分别相同，随后按这一地址核对参考映像。两张虚表仍各自检查，函数字节只计一次。
- [链接驱动](functions.py)按 Windows 引号规则还原命令行并统计 UTF-16 代码单元，不含 Wine 启动器。达到 30,000 个单元时，链接参数逐项写入带 BOM 的 UTF-16LE 响应文件 `probe.rsp`。报告保存实际命令、原参数列表和文件 SHA-256。链接后重新核对摘要，带 `--out` 的构建另存原文件。短命令仍直接传参。
- 需要核对别名或 TLS 的新构建会保留 `probe.map`。引用现成对象复查 `ltcg.map_aliases` 或 TLS 时须同时提供同目录的链接映射。
- `ltcg.alternate_names` 对调用端的外部名称设置 MSVC `/ALTERNATENAME`。构建时将链接映射表中的节号、节内偏移和虚拟地址解析为十六进制数，核对两个函数名对应的三项数值，记录映射表摘要。比较时要求被引用的代码节实际存在，禁止别名覆盖已有定义。用 `--object` 复查时采用配置中的符号关系，不能独立证明先前的链接结果。
- `exception_sections` 通过调用者、处理入口和帧信息的引用关系检查完整异常节。即使函数体待核对，指向处理入口和帧信息的 DIR32 操作数也须完整、无重叠且加数为零。异常节字节数与函数统计分开，纳入检查的任一异常节不一致都会导致检查失败。`pending_exception_sections` 必须属于待匹配函数，加 `--include-pending` 时一并核对。
- 跳转表使用同一代码节的局部符号。COFF 比较器按符号索引读取目标，核对所属节、节内偏移和有符号加数，越界引用直接拒绝。
- [gameobject](gameobject/linked/link.toml)、[tilemap](tilemap/linked/link.toml) 和 [regex](regex/linked/link.toml) 各有独立链接清单。`compare` 把完整代码节的差异列入 `text_diagnostics`，逐一归属到函数、异常节或未登记区间。诊断分类不改变严格检查结果。

## 首次基准核对

本机磁盘原件的 PE32 有 7 个节，最后一个节的文件范围结束于偏移 562,176。文件末尾还有 5,707,497 字节。该数值只是物理布局描述，未推断尾部内容。整文件验收覆盖全部 6,269,673 字节。

[历史映像生成工具](../tools/modules.py) 按虚拟地址重排节，运行时重定位和读不到的区域也会影响映像。早期目录 `work/modules-relocated/` 比完整目录少 dynamictexture.avs。清点结果只反映现有输入，不能证明历史映像与本次磁盘文件来自同一次采集。

## 重复构建与来源记录

```sh
python3 -I matching/reproduce.py --only fixture
python3 -I matching/reproduce.py
python3 -I matching/project.py inventory --prior work/modules-title
```

[构建对照表](controls.toml)中的对象不属于游戏。第一条命令只编译独立 PE 样本，并核对首次测试固定的 SHA-256。第二条还会用 GCC、pkg-config 和 libpng 编译仓库原有的三个 C 工具，并与 `work/` 下历史文件直接比较，可用 `--references` 指定历史文件所在目录。对照文件缺失、摘要变化、两次构建不一致或编译失败都返回 1。各目标独立报告，构建中不执行任何产物。该检查有意保留对本地工具版本的依赖，不要求其他环境生成相同产物。

每个目标的源码复制到两个独立临时目录。报告列出源码摘要、工具版本和文件摘要、显式环境、参数、依赖版本、产物摘要及首处差异。PE 样本的历史证据仅有固定摘要，`reference_checked` 为假。三个 Linux 工具的历史文件需先通过摘要校验，再与新产物直接比较。系统头文件与动态库没有逐个归档，因此该报告不能证明整个工具链可从零复原。

第三条比较两个历史映像目录。只在头部变化的文件也算差异。两个目录都符合完整清单且每对文件摘要相同才返回 0。现有 `modules-title` 缺少一项并有头部差异，所以这里预期返回 1。

[跨模块源码复核](shared-functions.md)使用四份独立构建的完整函数作为候选，将定位和冻结地址验证分开。

## 本地与 CI

AVS 改动按[源码复审流程](SOURCE_REVIEW.md)执行。先用 `python3 -IB matching/workflow.py plan 模块` 查范围，遇到共享脚本服务改动再用 `python3 -IB matching/script_abi.py plan` 查所有登记声明及同名调用。`python3 -IB matching/script_abi.py check` 用 Clang 的 i686 Windows 目标做语法和布局检查，不生成目标文件。需要 Python 3.11 或更高版本及支持该目标的 clang++。本地复验使用 Clang 23.1.7。

公开 CI 跑离线测试和公开源码的接口检查。真实文件、完整报告、编译器和生成物保留在本地。旧路线的 [DEVELOPMENT.md](../docs/DEVELOPMENT.md) 和 [HANDOFF.md](../HANDOFF.md) 只作历史参考。


### 多个函数共用异常处理节

每一项 `[[exception_sections]]` 都从所属函数的完整对象节出发，核对处理程序引用、帧引用、原始字节、重定位位置与类型、局部目标所在节与偏移以及外部符号。逐份重定位后与映像比较。各区域按映像地址只统计一次。

- `shared_data_with` 只共用此前已独立核对的帧数据。当前处理程序的代码仍须独立且不重叠。
- `shared_with` 共用此前独立核对的处理程序代码及其帧。若该处理程序已用 `shared_data_with` 指明独立帧的来源，直接按该来源验证帧。代码和数据各自的起点、长度与完整节内容都必须相同。[graphics_dx11](graphics_dx11/README.md) 的 0x7910 即为此例。
- 同一项不能同时指定两者。拒绝循环、同一区域的链式引用、指向尚未登记的函数以及与含捕获分支的帧共用。

### 单个无类型捕获分支

只有显式指定 `catch_all = true` 才按 x86 MSVC EH3 的单个 `catch (...)` 解析。当前只接受没有额外清理子程序的 88 字节帧。逐项核对函数信息、两条展开记录、一个 try 块、一条捕获记录和四个重定位。捕获入口由对象中的私有符号确定，必须位于所属函数的完整节内，不能指向重定位操作数。验证符号索引、节归属、引用来源与地址边界，其他布局不能走此路径。示例见 [lang_cgs](lang_cgs/README.md)。

[完整函数检查](functions.py)逐项检查 MSVC 主函数对 `__ehhandler$` 的直接重定位。处理程序缺少登记或归属错误时，报告列出 `unverified_handlers`，该函数不能通过。已登记的异常代码和帧仍须分别核对完整节及全部重定位。

[COFF 读取器](coff.py)仅对 `[ltcg]` 中 `private_initializers` 点名的静态对象提取编译器生成的初始化和退出函数。以 [composition](composition/README.md) 的 `staticTreeD` 为例，两节需有独立的私有函数符号和一致的节长记录。还要核对 `.CRT$XCU` 注册项、析构回调和 `_atexit` 引用。未登记的私有函数不沿用这项处理。
