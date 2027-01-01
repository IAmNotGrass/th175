# 普通菜单输入状态合成回归

仅验证已经公开源码的普通虚拟游戏输入更新；不涉及操作系统、物理设备、脚本 VM 或原插件。原创 fixture 将公开小段逻辑编入独立主机合成程序。仓库根目录运行：

`python3 -IB matching/review-candidates/round7/input-state/input-menu-state.py matching/input/model.cpp`

根代理实测 GCC -O0/-O2 两次各 48368 个情景与 6470080 个检查全部通过；独立审查使用 Clang 的独立配置同样通过。包含方向/动作等待、正常输入无效期、失焦缓存恢复单次回放、四组隔离。未新增历史字节，累计仍为 359，固定规范不变。
