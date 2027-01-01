# 两项 Squirrel 普通类型枚举历史验收

独立来源核对依据 [Squirrel v3.1 类型 getter](https://github.com/albertodemichelis/squirrel/blob/v3.1/squirrel/sqclosure.h)、[公开枚举](https://github.com/albertodemichelis/squirrel/blob/v3.1/include/squirrel.h)、[上游许可证](https://github.com/albertodemichelis/squirrel/blob/v3.1/COPYRIGHT)。

两项为独立完整普通类型元数据接口；各6字节、零重定位、不和旧登记及异常区域重叠。先独立确认四个已登记控制项，随后用固定 Clang 23.1.7 多单元执行两次默认、两次含待定。基线默认156/含待定162；晋升后默认158/含待定164。两项在最终四份报告均6/6，全部既有记录及22个异常结果逐项一致，来源复审成功，旧待定差异保持。

累计真实新增 **392 字节：20 个常量（278 字节）、6 个完整函数（114 字节）**。已通过的最小源码见本目录；两个方法尚未进固定220路径规范。未执行脚本、VM或目标。

工具身份说明：本次使用固定模块 `functions.py` 默认配置；独立只读核对确认当前固定编译器摘要验证通过且版本为 23.1.7。该身份仅属于当前比较工具，不据此推断历史原作者的真实编译器。
