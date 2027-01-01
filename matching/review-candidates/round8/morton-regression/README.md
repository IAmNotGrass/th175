# 普通 Morton 空间排序回归

原创合成算术期望与已经公开的空间排序 helper 比较；不涉及实际空间树节点插入、动态内存或目标程序。合法深度 0 到 8。独立 GCC/Clang 两种优化各通过；根代理独立 GCC -O0/-O2 两轮各 65536 个坐标及排列成员、589824 个祖先关系、87380 个子序关系、5029 个矩形最小包含正方形。已有函数字节不重复计入。

`python3 -IB matching/review-candidates/round8/morton-regression/morton-regression.py matching/vspace/model.cpp`
