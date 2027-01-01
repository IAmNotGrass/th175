# 跨模块复用的完整函数

四个已独立链接的 AVS 提供了 29 个符合筛选条件的 C++ 方法定义，按完整字节去重后有 21 种。在 21 份加载后映像中，20 种方法体通过了保守边界检查和全字节比较，共 62 个位置、2,974 字节，分布于 15 份映像。排除方法在自身来源模块中的命中后，还有 **13 种方法体、35 个位置、1,296 字节**，分布于 11 份映像。

这些位置提供后续反编译线索。相同机器指令可能来自不同源码，尤其是引用计数和简单的接口方法。不能据此确认目标符号名、类型或语义。不得将这些数字加到整段代码或 CRT 统计上。缺少命中也不能证明模块间没有共享代码。

## 从头复核

在仓库根执行。需要本地工具链、GNU objdump、四份源码和 21 份映像。输出使用新目录。

```sh
set -eu
root=work/matching/shared-rebuild
for module in random keybuffer dynamictexture dynamicshape
do
    python3 -IB matching/link_avs.py --module "$module" build --out "$root/$module"
    python3 -IB matching/link_avs.py --module "$module" compare "$root/$module/$module.avs" > "$root/$module/compare.json"
done
python3 -IB matching/sharing.py discover --build-root "$root" --snapshots work/modules-complete --addresses "$root/locations.json"
python3 -IB matching/sharing.py verify --build-root "$root" --snapshots work/modules-complete --addresses "$root/locations.json" --report "$root/report.json"
```

- [工具](sharing.py)核对每份构建记录中的 AVS、IOBJ 和 MAP 摘要，再按 MAP 核实每个源函数所属的 C++ 对象和完整链接内容。源候选限于具名 AVS 方法的可执行 COMDAT，至少 16 字节，零重定位，要求可完整解码的标准栈帧入口和返回边界。函数中的直接跳转必须落到函数内的指令起点。
- 定位要求目标可执行区内 16 字节对齐，前后有足够的填充或从节起点开始。多个位置、重叠区间和不完整候选不计。冻结文件绑定本轮构建摘要，换一轮构建后须重新定位。
- `verify` 按已登记的位置检查映像和构建摘要、完整区间和全部字节，不重新搜索。它只验证给定的清单，不能独立证明定位阶段找全了每个位置。
