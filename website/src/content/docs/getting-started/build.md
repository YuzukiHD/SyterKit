---
title: 环境搭建与编译
description: 安装交叉编译工具链、配置 defconfig 并编译 SyterKit 固件镜像
---

SyterKit 使用 **GNU Make + Kconfig + dt2c** 构建系统，支持源码树外编译（Out-of-tree，`O=` 参数），无需 CMake 或 Rust 环境即可完成常规 C 固件构建。

## 1. 安装主机依赖

在 Ubuntu / Debian Linux 主机上安装基础构建工具与 ARM32 裸机交叉编译器：

```sh
sudo apt-get update
sudo apt-get install -y build-essential gcc-arm-none-eabi flex bison     libncurses-dev pkg-config ripgrep
```

> **提示**：仓库内置了 Linux x86_64 静态链接的 `tools/bin/dt2c` 与配套头文件，常规编译无需初始化 `tools/dt2c` 子模块或安装 Rust。若需在非 x86_64 主机上编译，可通过 `git submodule update --init tools/dt2c` 后由 Cargo 自动构建，或通过 `DT2C=/path/to/dt2c DT2C_INCLUDE=/path/to/include` 指定外部安装。

### RISC-V 工具链说明

编译全志 RISC-V 平台（如 V821 / V861 / F101 / Avaota F1/F2 / YuzukiNeko）时，需安装与 Kconfig 所选 ISA/ABI 匹配的平头哥 XuanTie 900 工具链（例如 `Xuantie-900-gcc-elf-newlib-x86_64-V3.2.0`），并通过 `CROSS_COMPILE` 传入前缀：

```sh
make O=out avaota-f1_sram_defconfig
make O=out CROSS_COMPILE=/opt/xuantie/bin/riscv64-unknown-elf- -j$(nproc)
```

## 2. 编译流程总览

```mermaid
flowchart LR
    A["make list-defconfigs<br/>查看可用板卡/SoC配置"] --> B["make O=out &lt;board&gt;_defconfig<br/>生成 .config"]
    B --> C["make O=out menuconfig<br/>(可选) 交互式裁剪"]
    C --> D["make O=out -j$(nproc)<br/>执行完整构建"]
    D --> E["dt2c 解析 board.dts<br/>生成 fdt_generated.h"]
    E --> F["交叉编译 core/lib/drivers/app<br/>并分别链接 FEL / BIN ELF"]
    F --> G["mksunxi 校验补齐<br/>输出 fel.bin / card.bin / spi.bin"]
```

## 3. 配置与编译示例

以 **TinyVision (V851se/V851s3, ARM Cortex-A7)** 为例：

```sh
# 1. 列出所有板级与 SoC 级 defconfig
make list-defconfigs

# 2. 选择板卡配置（推荐使用 O=out 保持源码树整洁）
make O=out tinyvision_sram_defconfig

# 3. 并行编译全部选中应用
make O=out -j$(nproc)
```

如果只需要编译单个应用（例如 `syter_boot`）：

```sh
make O=out list-apps
make O=out syter_boot -j$(nproc)
```

## 4. 常用 Make 目标

| 目标命令 | 功能说明 |
| --- | --- |
| `make list-defconfigs` | 列出 `boards/` 与 `soc/` 下全部可用的默认配置 |
| `make menuconfig` | 启动 ncurses 交互式配置界面修改 `.config` |
| `make savedefconfig` | 生成最小化 `defconfig` 以便提交至仓库 |
| `make list-apps` | 列出当前配置启用的所有应用程序 |
| `make <app>` | 仅构建指定应用及其三类烧录镜像 |
| `make firmware` | 构建板级伴随固件（如协处理器固件） |
| `make utilities` | 构建独立 BL33 工具集 |
| `make artifacts` | 一次性构建应用镜像、伴随固件与工具 |
| `make check` | 校验 Makefile/Kconfig 结构、Doxygen 注释与全部 defconfig |
| `make test` | 运行主机端单元测试与 QEMU 测试 |
| `make docs` | 生成 Doxygen HTML API 文档 |
| `make clean` / `make distclean` | 清理构建产物 / 彻底清理含 `.config` |

## 5. 构建产物说明

编译完成后，每个应用会在 `out/build/<board>/<app_mode>/<app>/` 下生成 7 个文件：

| 文件名 | 用途 |
| --- | --- |
| `<app>_fel.bin` | 供 `xfel` 等工具通过 USB FEL 模式直接下载至 SRAM 运行的裸机镜像 |
| `<app>_card.bin` | 经 `mksunxi` 按 512B 对齐补齐并写入 eGON.BT0 校验和的 SD/eMMC 启动镜像 |
| `<app>_spi.bin` | 经 `mksunxi` 按 8KiB 对齐补齐并写入校验和的 SPI NOR / SPI NAND 启动镜像 |
| `<app>_fel.elf` / `<app>_bin.elf` | 带调试符号的 ELF 文件（供 GDB、objdump 分析） |
| `<app>_fel.map` / `<app>_bin.map` | GNU ld 链接内存布局映射表 |
