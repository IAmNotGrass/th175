# 原生 SDL3 运行依赖的发行来源与验证状态

日期：2027 年 1 月 2 日。本记录只针对公开第三方 SDL3 开发包、运行包及其基础发行库，不涉及游戏文件或历史目标。

## 配套发行来源

当前 `tools/prepare_sdl3.py` 固定的四个 Arch Linux 32 位运行包，在 [2026-09-06 官方 multilib 快照](https://archive.archlinux.org/repos/2026/09/06/multilib/os/x86_64/) 的公布元数据中全部找到完全一致的版本与 SHA-256。相同日期还有 [core](https://archive.archlinux.org/repos/2026/09/06/core/os/x86_64/) 和 [extra](https://archive.archlinux.org/repos/2026/09/06/extra/os/x86_64/) 快照。

| 包 | 版本 |
| --- | --- |
| `sdl3` 开发头 | 3.4.16-1 |
| `lib32-sdl3` | 3.4.16-1 |
| `lib32-glibc` | 2.44+r24+g16be1518495f-1 |
| `gcc`、`gcc-libs`、`lib32-gcc-libs` | 16.2.1+r23+gd564253eb6c8-1 |
| `binutils` | 2.47-4 |

这只是同发行版本定位，尚未确认 SDL 运行库的全部传递依赖闭包。后续不应把这些 Arch 库与另一发行版的 libc 或标准库未经验证地混装。

## 签名信任

依照 Arch 官方[发布签名验证说明](https://wiki.archlinux.org/title/Installation_guide#Verify_signature)及[已有 Linux 系统的 bootstrap 说明](https://wiki.archlinux.org/title/Install_Arch_Linux_from_existing_Linux)，先通过[官方发布页](https://archlinux.org/releng/releases/2026.09.01/)及官方开发者资料核对完整发行签名者指纹 `3E80CA1A8B89F69CBA57D98A76A5EF9054449A5C`。从独立运营的公共密钥服务器取得公钥，再核对实际主密钥的完整指纹；该次初始信任仍依赖官方 HTTPS 的身份声明，不是已有的独立 Arch PGP 信任链。

实际从[官方历史归档](https://archive.archlinux.org/iso/2026.09.01/)取得 `archlinux-bootstrap-2026.09.01-x86_64.tar.zst`；归档与官方公布的 SHA-256 `895661bdf6c64e91b7725874165fd05dd30c438d3ffec661671ab5cfb261ca58` 一致，使用该完整指纹对应的公钥核对官方 detached PGP 签名，实际验证退出 0。随后只提取了其中的 Arch 公钥环、信任列表和撤销列表，没有运行 bootstrap。

## 当前阻断

本次未取得该日期仓库可用的 detached database signature，但包记录各有 PGP 签名。对项目四个运行包以及 SDL 开发包、32 位 glibc 和 GCC 运行库，实际下载文件的 SHA-256 均与对应公布记录一致；这不是包签名验证或放行依据。

依照 [pacman-key 官方规范](https://man.archlinux.org/man/pacman-key.8.en#PROVIDING_A_KEYRING_FOR_IMPORT) 和 [TrustedOnly 规则](https://man.archlinux.org/man/pacman.conf.5.en#PACKAGE_AND_DATABASE_SIGNATURE_CHECKING)，应在独立工作区建立正常 Arch 局部信任，保留原始 master ownertrust 与撤销策略，并逐包验证来自充分可信、有效签名者的签名。标准 GnuPG 初始化在当前验证环境因 GPG agent 创建本地 socket 的权限限制失败，故**这些 Arch 软件包没有通过最终签名信任核验，也没有被提取、安装或用于编译或链接**。

此问题未证明上述发行包不可获得，也未证明项目无法构建。已经通过的独立 Debian i386 C/C++ 编译和链接只属于另外一个明确分离的普通环境，不能替代这里待完成的 Arch 运行库验证。本记录不计历史字节匹配。
