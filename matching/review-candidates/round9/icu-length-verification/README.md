# ICU 71.1 普通长度元数据历史比较

新增两个独立完整普通接口，均来自 ICU 71.1 已公开接口语义：

| 接口 | 已覆盖字节 | 结果 |
| --- | ---: | --- |
| UnicodeString::hasShortLength | 11 | 完整一致 |
| UnicodeString::isEmpty | 10 | 完整一致 |

独立审查通过实际公开导出身份确定各自唯一完整且互不重叠的范围，并核对当前历史登记与完整模块联结范围，不记重复对象。两项均无重定位。普通长度元数据合成测试验证 3117 个常规有效状态、6234 项断言。来源可参阅 [ICU 71.1 UnicodeString 声明与实现](https://github.com/unicode-org/icu/blob/release-71-1/icu4c/source/common/unicode/unistr.h)、[UBool 公共类型](https://github.com/unicode-org/icu/blob/release-71-1/icu4c/source/common/unicode/umachine.h) 及 [ICU 许可证](https://github.com/unicode-org/icu/blob/release-71-1/icu4c/LICENSE)。

固定工具实际比较使用基线、候选含待定、候选晋升三组独立重复编译；默认/含待定各双次。原默认76、含待定82条，候选晋升后分别78及84条。新增两接口在默认与含待定四个最终报告均完整一致；全部既有记录逐项相同、无异常区域退化，最终来源审查成功，既有待定仍保留。修正独立镜像的公共脚本接口清单版本后，基线来源审查复跑同样成功。

本次实际历史累计由359增至 **380 字节：20 个独立常量（278 字节），4 个完整函数（102 字节）**。固定公开规范仍为既有220路径，其中仅最初16字节已纳入规范；另有六个最小常量声明已作为独立候选公开。此处保存新增接口的技术证明，不公开尚未单独授权的候选正文、原件、私有登记或地址，也不将宿主合成测试次数增加到历史匹配统计。
