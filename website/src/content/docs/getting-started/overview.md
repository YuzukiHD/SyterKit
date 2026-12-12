---
title: 项目概述
description: 了解 SyterKit 的定位、设计哲学、核心能力与目录结构
---

**SyterKit**（当前版本 `v0.5.0`）是一个专为全志（Allwinner）系列 SoC 设计的轻量级、静态化**裸机固件框架（Bare-Metal Firmware Framework）**与**引导加载程序工具集（Bootloader Toolkit）**。

与传统通用 Bootloader（如 U-Boot）相比，SyterKit 追求极致的体积控制、透明的初始化流程与零隐式全局状态，适用于：

- **一级引导程序（SPL / Boot0 替代）**：在芯片片上 SRAM 中完成时钟、串口、PMU、DRAM/PSRAM 初始化，并从 SD/eMMC、SPI-NOR、SPI-NAND 或 UFS 加载 Linux 内核 / OpenSBI / TF-A / RTOS。
- **板级 Bring-up 与硬件验证**：在芯片回片或新板卡调试阶段快速运行 DDR 校准、`memtester`、`coremark`、OLED/LCD 显示、USB FEL 与 PCIe/UFS 测试。
- **eFEX 返回式芯片初始化固件**：通过全志 FEL 协议在主机侧动态注入参数（`efex_param_area`），完成 DRAM/PMU 初始化后返回 BROM。
- **异构多核（AMP）引导**：通过 `remoteproc` 驱动加载并启动协处理器（如 XuanTie E907、C906、HiFi4 DSP、AR100、Andes A27L2）。

## 顶层架构速览

```mermaid
flowchart TB
    subgraph Build["编译与配置层"]
        Kconfig["Kconfig 配置 (.config)"]
        DTS["板级设备树 (board.dts)"]
        DT2C["dt2c 编译期转换工具"]
        Kbuild["GNU Make / Kbuild 构建系统"]
    end

    subgraph App["应用组合层 (boards/&lt;board&gt;/&lt;app&gt;)"]
        Main["应用 main() 入口"]
        Comp["组件层 (CoreMark / Memtester)"]
    end

    subgraph Core["核心服务与库 (core/ & lib/)"]
        CLI["CLI Shell"]
        Log["Log / Format / VT"]
        Img["Image Loader / ELF / FatFS / libfdt"]
        EFEX["eFEX 参数区"]
    end

    subgraph Drivers["外设驱动层 (drivers/ - 22 个子系统)"]
        D1["基础: CLK / GPIO / INTC / Serial / RTC / SID / SoC"]
        D2["内存与电源: DRAM / PSRAM / PMU (AXP)"]
        D3["存储与总线: MMC / MTD / SPI / SPIF / UFS / I2C / DMA / PWM"]
        D4["高速与多媒体: Display / USB / PCIe / RemoteProc"]
    end

    subgraph Arch["CPU 架构层 (arch/)"]
        ARM["ARM32 (start.S / MMU / GIC / Timer / Cache)"]
        RISCV["RISC-V RV32/RV64 (E907 / C906 / C907 / CLIC / PLIC)"]
    end

    Kconfig --> Kbuild
    DTS --> DT2C --> Kbuild
    Main --> Comp
    Main --> Core
    Main --> Drivers
    Core --> Drivers
    Drivers --> Arch
```

## 仓库目录结构

| 目录 / 文件 | 说明 |
| --- | --- |
| `arch/` | CPU 架构相关启动汇编、链接脚本模板（`syterkit.lds.S` / `efex.lds.S`）、MMU、Cache、Timer、异常处理与回溯（`arm/`、`riscv/`） |
| `boards/` | 各开发板的 `board.c`、`board.dts`、`head.c`、`configs/`（`*_defconfig`）以及 SRAM / DRAM 应用程序（`app_sram/`、`app_dram/`） |
| `soc/` | 按 SoC 组织的芯片级配置与返回式 `app_efex` 固件（`sun8iw21`、`sun252iw1`、`sun55iw3`、`sun60iw2` 等） |
| `drivers/` | 22 个独立外设驱动子系统，采用“通用协议层 + SoC 专有实现”分层组织 |
| `components/` | 可选独立功能组件，包含 `coremark`（EEMBC 基准测试）与 `memtester`（内存压力测试） |
| `core/` | 固件核心运行时：CLI Shell、日志系统（`log`）、堆栈回溯（`backtrace`）、内核镜像加载（`image`）、虚拟终端（`vt`）、eFEX 参数解析与软件定时器（`os`） |
| `lib/` | 裸机基础库：轻量级 `stdlib`/`string`/`ctype`/`malloc`、ELF32/64 加载器、`FatFS`、`libfdt` |
| `dts/` | 编译期设备树头文件、`dts/bindings/` YAML 校验规则与 `dts/include/dt-compatible/` 内联读取器 |
| `include/` | 全局公共头文件，与 `drivers/`、`core/`、`lib/` 一一对应 |
| `rust/` | 可选的裸机 Rust FFI 封装 crate 与示例应用 |
| `scripts/` | 模块化 GNU Make 构建脚本（`Makefile.config`、`Makefile.target`、`Makefile.devicetree`、`Makefile.images` 等）与 Kconfig 源码 |
| `tools/` | 主机端构建辅助工具（`mksunxi`、`bin2array`、`bin2asm`、`mkbacktrace`）及预编译 `dt2c` 二进制 |
| `test/` | 主机端单元测试与 QEMU 集成测试套件 |
