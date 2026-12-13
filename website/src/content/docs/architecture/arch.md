---
title: CPU Architecture Layer (ARM & RISC-V)
description: Startup assembly, MMU, cache, timers, SMP, and exception backtrace support for ARM32 and RISC-V (RV32/RV64)
---

The `arch/` directory abstracts ISA-specific details and exposes a common set of low-level primitives (`io.h`, `barrier.h`, `cache.h`, `mmu.h`, `timer.h`, `interrupt.h`, `jmp.h`) to `core/`, `lib/`, and `drivers/`.

## Supported Architectures

```mermaid
flowchart LR
    ARCH["arch/ Common Primitives"] --> ARM["arch/arm/ (ARMv7-A / ARM32)"]
    ARCH --> RV["arch/riscv/ (RV32 / RV64)"]

    ARM --> ARM_CPU["Cortex-A7 / A53 / A55 / A73 / A76<br/>(AArch32 Boot State)"]
    ARM --> ARM_FEAT["start.S / efex.S / mmu.c<br/>GIC-400 / Arch Timer / EABI"]

    RV --> RV_E907["cpu/e907 (XuanTie E907 RV32)"]
    RV --> RV_C906["cpu/c906 (XuanTie C906 RV64)"]
    RV --> RV_C907["cpu/c907 (XuanTie C907 RV32/RV64 + SMP)"]
    RV --> RV_FEAT["CSR / CLIC / PLIC / SMP<br/>riscv32 & riscv64 backtrace"]
```

## Common Architecture Header Contract

| Header | Core APIs | Description |
| --- | --- | --- |
| `<io.h>` | `read8/16/32/64`, `write8/16/32/64`, `setbits_le32`, `clrbits_le32`, `clrsetbits_le32` | MMIO register access and bit manipulation |
| `<barrier.h>` | `dsb()`, `isb()`, `dmb()`, `mb()`, `rmb()`, `wmb()` | Memory and instruction synchronization barriers |
| `<cache.h>` | `icache_enable/disable`, `dcache_enable/disable`, `flush_dcache_range`, `invalidate_dcache_range` | Instruction and data cache maintenance (required for DMA and kernel handoff) |
| `<mmu.h>` | `mmu_enable`, `mmu_disable`, `arm32_mmu_enable` | Memory attributes and 1:1 identity-mapped page tables |
| `<timer.h>` | `time_us()`, `time_ms()`, `udelay()`, `mdelay()`, `sdelay()` | High-resolution timing and delays backed by ARM Generic Timer or RISC-V `mtime` |
| `<interrupt.h>` | `arch_local_irq_enable/disable`, `arch_interrupt_init` | Local IRQ control and architecture interrupt entry |
| `<smp.h>` (RISC-V) | `smp_boot_secondary`, multicore sync primitives | Secondary core bring-up (e.g., dual-core C907 on Avaota F2 for dual-core CoreMark) |
| `<jmp.h>` | `jmp_to_fel()`, `boot_kernel()` | Handoff to the next-stage kernel or return to BROM FEL |

## ARM32 vs RISC-V Startup Differences

- **ARM32 (`arch/arm/start.S`)**: Boots in SVC mode, disables I/D-Cache and MMU, saves the FEL context (`fel_stash`), configures the exception vector table (`VBAR`), sets up the stack, zeroes `.bss`, and enters `main()`. `arch/arm/mmu.c` provides 1 MiB section page tables to enable write-back caching on DRAM for faster booting.
- **RISC-V (`arch/riscv/cpu/*/start.S`)**: Handles XuanTie extension CSRs (such as `mxstatus`, `mhcr`, `mcor`, and `mhint` to enable BTB/BHT/L0BTB and I/D-Cache), and supports both RV32 and RV64 word sizes along with CLIC and PLIC interrupt controllers.
