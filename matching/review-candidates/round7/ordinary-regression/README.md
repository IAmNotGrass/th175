# 第三轮普通回归补充

本轮不增加历史匹配字节：累计实际验收仍为 20 个独立常量（278 字节）及 2 个完整普通函数（81 字节），合计 359 字节。公开固定规范仍只整合第一项 16 字节；其余已公开候选声明、技术摘要与待审源码不得误作规范覆盖。

## 合成准备态几何

`geometry-prepared.py` 仅在临时目录从当前已公开的几何模型中选取测试所需范围，编译独立合成 fixture，退出时清除临时结果。它不复制模型进仓库。命令（仓库根目录）：

```sh
python3 -IB matching/review-candidates/round7/ordinary-regression/geometry-prepared.py matching/vspace/model.cpp
```

独立审查使用 GCC/Clang 与 -O0/-O2 四种组合，每组 253226 项判断全部通过；根代理另用 GCC 两种优化配置重复确认。包括点、圆、矩形、菱形及右上三角形的合法准备态解析、接触边界、对称性和计数；未实现交叉辅助会立即中止而非模拟实现，不在验收范围。本测试不是历史 x86 字节对照。

## 独立观察槽数值合同

`status-driver.cpp` 及 `status-synthetic.cpp` 为自造独立测试和自造实现，不携带待公开的历史候选正文或其输入路径。

```sh
d=matching/review-candidates/round7/ordinary-regression
c++ -std=c++17 -Wall -Wextra -Werror -O0 "$d/status-driver.cpp" "$d/status-synthetic.cpp" -o /tmp/th175-status-test
/tmp/th175-status-test
```

换 -O2 同样通过。每种配置 24 次调用，检查两观察槽独立、整数和浮点准确位表示、读取无状态副作用、单次只发布一个结果、重复值和归零。测试合同与真实目标独立；仅将来另行获授权的实现可以通过同一抽象接口接入，此测试不表示目标已运行，也不改变既有字节验收。

## 候选范围

普通 Composition 复查 13 张表、279 个入口槽，没有新增小函数；普通 Graphics 复查已有尺寸及状态查询、候选调用，没有发现新的合格窄函数。未将运行库包装、复杂资源辅助或既登记条目充作进度。公开固定 220 路径核对仍一致。
