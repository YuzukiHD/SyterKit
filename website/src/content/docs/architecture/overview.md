---
title: Architecture & Boot Flow
description: Layered software architecture, memory layout, and bare-metal boot flow from BROM to OS kernel in SyterKit
---

SyterKit uses a static, layered architecture. Peripheral instances, clock parameters, and board topology are resolved at compile time, while each application's `main()` explicitly sequences hardware initialization. This keeps startup fast and predictable within small on-chip SRAM footprints (typically 32 KiB to 128 KiB).

## Layered System Architecture

```mermaid
flowchart TB
    subgraph L4["Applications & Components (boards/ & components/)"]
        APP["Applications (syter_boot / cli_test / usb_test / app_efex)"]
        COMP["Optional Components (CoreMark / Memtester)"]
    end

    subgraph L3["Core Services & Libraries (core/ & lib/)"]
        LOG["Logging & Formatting (printk / uart_printf)"]
        CLI["Interactive Shell (msh)"]
        IMG["Image Loaders (zImage / uImage / ELF32/64)"]
        FS["Filesystem & DTB (FatFS / libfdt / fdt_wrapper)"]
        VT["Virtual Terminal (VT) & Software Timer (OS) & Backtrace"]
    end

    subgraph L2["Compile-Time DT & Three-Layer Drivers (dts/ & drivers/)"]
        DTR["always_inline DT Readers (dts/include/dt-compatible/)"]
        DRV["22 Peripheral Drivers (Common Layer + SoC ops Tables)"]
    end

    subgraph L1["CPU Architecture Layer (arch/)"]
        ARM["ARM32 (start.S / MMU / Cache / Timer / Exception)"]
        RV["RISC-V RV32/RV64 (E907 / C906 / C907 / CSR / SMP)"]
    end

    subgraph L0["Hardware & BROM"]
        HW["SoC Hardware (SRAM / CCU / DRAM / PIO / MMC / SPI / USB / UFS / PCIe)"]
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

## Bare-Metal Boot Sequence

```mermaid
sequenceDiagram
    participant BROM as On-Chip BROM
    participant Head as eGON.BT0 Header (head.c)
    participant Start as Assembly Entry (start.S)
    participant Main as Application main()
    participant Drivers as Drivers (CLK/UART/PMU/DRAM/Storage)
    participant Payload as Next-Stage Payload (Linux/OpenSBI/TF-A/RTOS)

    BROM->>Head: Verify "eGON.BT0" magic and 32-bit checksum
    Head->>Start: Jump to reset entry
    Start->>Start: Disable IRQ/MMU/Cache, set SP, zero .bss
    Start->>Main: Call C entry main()
    Main->>Drivers: sunxi_serial_init() sets up early UART console
    Main->>Drivers: sunxi_clk_init() initializes PLLs and bus clocks
    Main->>Drivers: sunxi_i2c_init() + pmu_axp*_init() configures voltage rails
    Main->>Drivers: sunxi_dram_init() initializes external DDR / PSRAM
    Main->>Drivers: Initialize storage drivers (MMC / SPI-NOR / SPI-NAND / UFS)
    Main->>Payload: Load kernel and DTB via FatFS or raw blocks, disable cache, jump
```

## Dual Linker Scripts (FEL vs BIN)

At link time, SyterKit builds two ELF variants for the same application:

| Link Variant | Linker Script | Artifact Suffix | Typical Use |
| --- | --- | --- | --- |
| **FEL Image** | `link_fel.ld` (preprocessed from `syterkit.lds.S`) | `*_fel.bin` / `*_fel.elf` | Preserves BROM FEL return context for `xfel write` + `xfel exec` debugging |
| **BIN Image** | `link_bin.ld` (preprocessed from `syterkit.lds.S`) | `*_card.bin` / `*_spi.bin` / `*_bin.elf` | Includes the `eGON.BT0` header, padded to 512B (SD) or 8 KiB (SPI) with checksum via `mksunxi` |
| **eFEX Image** | `arch/*/efex.lds.S` | `*_efex.bin` | Links a fixed 4 KiB `efex_param_area` and returns control to BROM upon completion |
