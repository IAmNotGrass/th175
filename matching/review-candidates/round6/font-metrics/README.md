# 新的普通字体度量 slot20：真实签名和部分状态类型

该目标此前未登记，公开虚表中留下错误的无参数 void 占位声明。由相邻16个既有普通方法确认唯一虚表，并独立确认真实连续函数和正常契约。实际参数为两个 int 输出指针，返回 int 状态；正常度量读标准 FreeType glyph metrics 横/纵 advance，以 26.6 固定点转换为整数，再分别提高到至少 bitmap width/rows。已确认正常阈值字段判断以及普通状态的 handle→face→glyph 路径。

FreeType 官方结构定义与实际普通字段一致：[Face](https://freetype.org/freetype2/docs/reference/ft2-face_creation.html#ft_facerec)、[GlyphSlot 和 Metrics](https://freetype.org/freetype2/docs/reference/ft2-glyph_retrieval.html#ft_glyphslotrec)、[Bitmap](https://freetype.org/freetype2/docs/reference/ft2-basic_types.html#ft_bitmap)。本目录独立检查也使用已安装公开头编译 x86 断言通过。源中仅定义真实访问范围的部分结构及本调用的有符号普通比较，不声称完整原对象或特定 FreeType 发行版。

自然完整方法候选：实际固定编译器输出的普通签名已核对，普通固定点标量关联也以唯一直接同值原引用核实。两份默认15/16/0均通过，两份含待定15/18/0；原17普通及异常逐项不变，复审0、诊断1，新目标两次均未完全匹配，差141且长度不同。因此完整方法不进入规范。

另将真实签名、普通 handle 字段及 field20 有类型部分单独复验：两份默认15/16/0、两份待定15/17/0原各普通与异常完整逐项不变，复审0、诊断1。独立复审及公开标准 ABI 均支持这些真实接口和状态类型，保留既有虚表位置和已知前缀大小，只接受类型/签名，不增加匹配字节或函数数。

自包含普通合成8组通过（阈值、正固定点数的截断、两个独立位图最小值、状态和曲线表保持），额外 x86 公开结构断言通过；不读取或处理字体文件、目标运行时。两份补丁均 dry-run 成功。

```sh
g++ -m32 -std=c++17 -I/usr/include/freetype2 -fsyntax-only free-type-public-layout.cpp
python3 -IB test_font_metric.py matching/font_ft/model.cpp
```

后者需要在独立完整候选源上运行；当前规范只接受真实类型/签名，不能据类型澄清声称方法覆盖。
