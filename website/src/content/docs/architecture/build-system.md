---
title: 构建系统 (Make & Kconfig)
description: 解析 SyterKit 模块化 GNU Make 脚本、Kconfig 裁剪机制与主机工具链协作流程
---

SyterKit 的根 `Makefile` 极其简洁，按固定顺序引入 `scripts/` 下的 9 个模块化构建脚本，完整复现了 Linux Kernel 风格的 Kconfig 与 `O=` 树外构建体验。

## 构建脚本执行顺序

```mermaid
flowchart LR
    M["根 Makefile"] --> C["Makefile.config<br/>加载 Kconfig / .config"]
    C --> T["Makefile.target<br/>推导 ARCH / SOC / BOARD / CFLAGS"]
    T --> DT["Makefile.devicetree<br/>收集选中驱动并运行 dt2c"]
    DT --> R["Makefile.rust<br/>(可选) 编译裸机 Rust staticlib"]
    R --> P["Makefile.prepare<br/>生成 config.h 与链接脚本 .ld"]
    P --> I["Makefile.images<br/>编译 obj-y 并链接生成三类镜像"]
    I --> H["Makefile.host<br/>编译 mksunxi 等主机工具"]
```

## 关键模块职责

| 脚本文件 | 核心职责 |
| --- | --- |
| `scripts/Makefile.config` | 编译主机端 `conf` / `mconf` 工具，提供 `*_defconfig`、`menuconfig`、`savedefconfig`、`list-defconfigs` 目标 |
| `scripts/Makefile.target` | 根据 `CONFIG_ARCH_ARM` / `CONFIG_ARCH_RISCV`、`CONFIG_SYS_SOC`、`CONFIG_SYS_BOARD` 自动推导交叉编译器、编译选项与头文件搜索路径 |
| `scripts/Makefile.devicetree` | 遍历启用的 `drivers/` Kbuild 对象列表生成 `selected-drivers` 清单，调用 `dt2c` 生成板级隔离目录 `.obj/boards/<board>/dt2c/include/generated/fdt_generated.h` |
| `scripts/Makefile.rust` | 当开启 `CONFIG_RUST` 时，调用 Cargo 构建 `no_std` 静态库并链接进固件 |
| `scripts/Makefile.prepare` | 预处理 `arch/*/syterkit.lds.S` 生成 `link_fel.ld` 与 `link_bin.ld`，生成 `include/generated/config.h` |
| `scripts/Makefile.images` | 递归收集 `core/`、`lib/`、`drivers/`、`components/`、`boards/` 的 `obj-y`，为每个启用应用执行编译、链接、objcopy 与 `mksunxi` 校验和封包 |
| `scripts/Makefile.host` | 编译 `tools/mksunxi.c`、`bin2array.c`、`bin2asm.c`、`mkbacktrace.c` |
| `scripts/Makefile.check` | 执行 `utils/check-build-structure.sh` 校验仓库构建规范、Doxygen 注释与 Kconfig 约束 |

## 主机辅助工具 (`tools/`)

- **`mksunxi`**：计算全志 `eGON.BT0` 启动头的 32 位累加校验和，并按 SD/eMMC（512 字节）或 SPI Flash（8192 字节）边界补齐镜像长度。
- **`bin2array` / `bin2asm`**：将二进制载荷（如协处理器固件、字库、Logo 图片）转换为 C 数组或汇编 `.incbin` 对象。
- **`mkbacktrace`**：在开启 `CONFIG_BACKTRACE` 完整符号模式时提取 ELF 符号表并注入镜像，供异常发生时打印函数名。
- **`dt2c`**：编译期设备树解析与 C 代码生成工具。
