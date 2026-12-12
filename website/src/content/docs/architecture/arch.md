---
title: CPU 架构层 (ARM & RISC-V)
description: 详解 SyterKit 对 ARM32 与 RISC-V (RV32/RV64) 的启动汇编、MMU、Cache、定时器、SMP 与异常回溯实现
---

`arch/` 目录屏蔽了不同 CPU 指令集架构（ISA）的底层差异，为上层 `core/`、`lib/` 和 `drivers/` 提供统一的底层原语（`io.h`、`barrier.h`、`cache.h`、`mmu.h`、`timer.h`、`interrupt.h`、`jmp.h`）。

## 架构支持矩阵

```mermaid
flowchart LR
    ARCH["arch/ 统一原语层"] --> ARM["arch/arm/ (ARMv7-A / ARM32)"]
    ARCH --> RV["arch/riscv/ (RV32 / RV64)"]

    ARM --> ARM_CPU["Cortex-A7 / A53 / A55 / A73 / A76<br/>(AArch32 启动态)"]
    ARM --> ARM_FEAT["start.S / efex.S / mmu.c<br/>GIC-400 / Arch Timer / EABI"]

    RV --> RV_E907["cpu/e907 (XuanTie E907 RV32)"]
    RV --> RV_C906["cpu/c906 (XuanTie C906 RV64)"]
    RV --> RV_C907["cpu/c907 (XuanTie C907 RV32/RV64 + SMP)"]
    RV --> RV_FEAT["CSR / CLIC / PLIC / SMP<br/>riscv32 & riscv64 backtrace"]
```

## 统一架构头文件契约

| 头文件 | 核心接口 | 说明 |
| --- | --- | --- |
| `<io.h>` | `read8/16/32/64`, `write8/16/32/64`, `setbits_le32`, `clrbits_le32`, `clrsetbits_le32` | MMIO 寄存器读写与位操作 |
| `<barrier.h>` | `dsb()`, `isb()`, `dmb()`, `mb()`, `rmb()`, `wmb()` | 内存屏障与指令同步屏障 |
| `<cache.h>` | `icache_enable/disable`, `dcache_enable/disable`, `flush_dcache_range`, `invalidate_dcache_range` | 指令/数据缓存维护（DMA 与内核跳转前必用） |
| `<mmu.h>` | `mmu_enable`, `mmu_disable`, `arm32_mmu_enable` | 内存属性与 1:1 恒等映射页表配置 |
| `<timer.h>` | `time_us()`, `time_ms()`, `udelay()`, `mdelay()`, `sdelay()` | 基于 ARM Generic Timer 或 RISC-V `mtime` 的高精度延时与计时 |
| `<interrupt.h>` | `arch_local_irq_enable/disable`, `arch_interrupt_init` | 本地中断开关与架构级中断入口 |
| `<smp.h>` (RISC-V) | `smp_boot_secondary`, 多核同步原语 | 支持如 Avaota F2 双核 C907 并行运行（CoreMark 双核模式等） |
| `<jmp.h>` | `jmp_to_fel()`, `boot_kernel()` | 跳转至下一阶段内核或返回 BROM FEL |

## ARM32 vs RISC-V 启动差异

- **ARM32 (`arch/arm/start.S`)**：从 SVC 模式启动，关闭 I/D-Cache 与 MMU，保存 FEL 上下文（`fel_stash`），初始化异常向量表（VBAR），设置栈并清零 `.bss` 后进入 `main()`；`arch/arm/mmu.c` 提供 1 MiB Section 页表用于开启 DRAM Write-Back Cache 加速引导。
- **RISC-V (`arch/riscv/cpu/*/start.S`)**：区分平头哥 XuanTie 扩展 CSR（如 `mxstatus`、`mhcr`、`mcor`、`mhint` 用于开启 BTB/BHT/L0BTB 与 I/D-Cache），并分别支持 RV32 与 RV64 两种字长及 CLIC/PLIC 中断控制器。
