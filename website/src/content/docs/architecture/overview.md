---
title: 总体架构与启动流程
description: 深入解析 SyterKit 的分层软件架构、内存布局与从 BROM 到操作系统内核的完整启动链路
---

SyterKit 采用高度精简、完全静态的分层架构。所有外设实例、时钟配置与板级拓扑在编译期确定，由各应用程序自身的 `main()` 显式编排初始化顺序，从而在片上 SRAM（通常仅 32 KiB ~ 128 KiB）内实现极速启动。

## 层次化系统架构图

```mermaid
flowchart TB
    subgraph L4["应用与组件层 (boards/ & components/)"]
        APP["应用程序 (syter_boot / cli_test / usb_test / app_efex)"]
        COMP["可选组件 (CoreMark / Memtester)"]
    end

    subgraph L3["核心服务与基础库 (core/ & lib/)"]
        LOG["日志与格式化 (printk / uart_printf)"]
        CLI["交互式 Shell (msh)"]
        IMG["镜像加载 (zImage / uImage / ELF32/64)"]
        FS["文件系统与 DTB (FatFS / libfdt / fdt_wrapper)"]
        VT["虚拟文本终端 (VT) & 软件定时器 (OS) & Backtrace"]
    end

    subgraph L2["编译期设备树与三层驱动模型 (dts/ & drivers/)"]
        DTR["always_inline DT 读取器 (dts/include/dt-compatible/)"]
        DRV["22 个外设驱动 (通用协议层 + SoC ops 表)"]
    end

    subgraph L1["架构抽象层 (arch/)"]
        ARM["ARM32 (start.S / MMU / Cache / Timer / Exception)"]
        RV["RISC-V RV32/RV64 (E907 / C906 / C907 / CSR / SMP)"]
    end

    subgraph L0["硬件与 BROM"]
        HW["Allwinner SoC (SRAM / CCU / DRAM / PIO / MMC / SPI / USB / UFS / PCIe)"]
    end

    APP --> COMP
    APP --> L3
    APP --> DTR
    APP --> DRV
    DTR --> DRV
    L3 --> DRV
    DRV --> L1
    L1 --> L0
```

## 完整裸机启动时序

```mermaid
sequenceDiagram
    participant BROM as 全志片上 BROM
    participant Head as eGON.BT0 头 (head.c)
    participant Start as 汇编入口 (start.S)
    participant Main as 应用 main()
    participant Drivers as 外设驱动 (CLK/UART/PMU/DRAM/Storage)
    participant Payload as 下一阶段载荷 (Linux/OpenSBI/TF-A/RTOS)

    BROM->>Head: 校验魔数 "eGON.BT0" 与 32-bit 校验和
    Head->>Start: 跳转至 reset 入口
    Start->>Start: 关闭中断与 MMU/Cache，设置栈指针 SP，清零 .bss
    Start->>Main: 调用 C 语言入口 main()
    Main->>Drivers: sunxi_serial_init() 建立早期串口控制台
    Main->>Drivers: sunxi_clk_init() 初始化 PLL 与总线时钟
    Main->>Drivers: sunxi_i2c_init() + pmu_axp*_init() 配置核心电压轨
    Main->>Drivers: sunxi_dram_init() 初始化外部 DDR / PSRAM
    Main->>Drivers: 初始化存储驱动 (MMC / SPI-NOR / SPI-NAND / UFS)
    Main->>Payload: 通过 FatFS / 裸块读取加载内核与 DTB，关 Cache 并跳转
```

## 双链接脚本机制 (FEL vs BIN)

SyterKit 在链接阶段会为同一个应用同时生成两套 ELF 产物：

| 链接变体 | 链接脚本 | 产物后缀 | 典型用途 |
| --- | --- | --- | --- |
| **FEL 镜像** | `link_fel.ld`（由 `syterkit.lds.S` 预处理） | `*_fel.bin` / `*_fel.elf` | 保留 BROM FEL 返回上下文，适配 `xfel write` + `xfel exec` 调试 |
| **BIN 镜像** | `link_bin.ld`（由 `syterkit.lds.S` 预处理） | `*_card.bin` / `*_spi.bin` / `*_bin.elf` | 包含完整 `eGON.BT0` 头部，经 `mksunxi` 按 512B（SD）或 8KiB（SPI）对齐并写入校验和 |
| **eFEX 镜像** | `arch/*/efex.lds.S` | `*_efex.bin` | 链接固定 4 KiB `efex_param_area` 参数区，执行完毕后返回 BROM |
