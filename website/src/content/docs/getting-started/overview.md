---
title: Project Overview
description: Positioning, use cases, high-level architecture, and repository layout of SyterKit
---

**SyterKit** (current version `v0.5.0`) is a lightweight, static **bare-metal firmware framework** and **bootloader toolkit** for ARM and RISC-V SoCs.

Compared with general-purpose bootloaders such as U-Boot, SyterKit prioritizes small binary footprint, explicit initialization flows, and zero implicit global state. Typical use cases include:

- **First-stage bootloader (SPL / Boot0 replacement)**: Initializes clocks, UART, PMU, and DRAM/PSRAM in on-chip SRAM, then loads Linux, OpenSBI, TF-A, or an RTOS from SD/eMMC, SPI-NOR, SPI-NAND, or UFS.
- **Board bring-up and hardware validation**: Runs DDR calibration, `memtester`, `coremark`, OLED/LCD display checks, USB FEL, and PCIe/UFS tests during silicon bring-up or new board debug.
- **Returnable eFEX initialization firmware**: Accepts host-injected runtime parameters (`efex_param_area`) over the FEL protocol, initializes DRAM and PMU, and returns control to BROM.
- **Heterogeneous multicore (AMP) boot**: Loads and boots companion cores (such as XuanTie E907, C906, HiFi4 DSP, AR100, and Andes A27L2) via the `remoteproc` driver.

## High-Level Architecture

```mermaid
flowchart TB
    subgraph Build["Build & Configuration Layer"]
        Kconfig["Kconfig (.config)"]
        DTS["Board Device Tree (board.dts)"]
        DT2C["dt2c Compile-Time Converter"]
        Kbuild["GNU Make / Kbuild System"]
    end

    subgraph App["Application Layer (boards/&lt;board&gt;/&lt;app&gt;)"]
        Main["Application main() Entry"]
        Comp["Components (CoreMark / Memtester)"]
    end

    subgraph Core["Core Services & Libraries (core/ & lib/)"]
        CLI["CLI Shell"]
        Log["Log / Format / VT"]
        Img["Image Loader / ELF / FatFS / libfdt"]
        EFEX["eFEX Parameter Area"]
    end

    subgraph Drivers["Peripheral Drivers (drivers/ - 22 Subsystems)"]
        D1["Base: CLK / GPIO / INTC / Serial / RTC / SID / SoC"]
        D2["Memory & Power: DRAM / PSRAM / PMU (AXP)"]
        D3["Storage & Buses: MMC / MTD / SPI / SPIF / UFS / I2C / DMA / PWM"]
        D4["High-Speed & Multimedia: Display / USB / PCIe / RemoteProc"]
    end

    subgraph Arch["CPU Architecture Layer (arch/)"]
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

## Repository Layout

| Directory / File | Description |
| --- | --- |
| `arch/` | Architecture startup assembly, linker script templates (`syterkit.lds.S` / `efex.lds.S`), MMU, cache, timer, exception handling, and backtrace (`arm/`, `riscv/`) |
| `boards/` | Per-board `board.c`, `board.dts`, `head.c`, `configs/` (`*_defconfig`), and SRAM/DRAM applications (`app_sram/`, `app_dram/`) |
| `soc/` | SoC-level configurations and returnable `app_efex` firmware (`sun8iw21`, `sun252iw1`, `sun55iw3`, `sun60iw2`, etc.) |
| `drivers/` | 22 independent peripheral driver subsystems split into common protocol layers and SoC-specific implementations |
| `components/` | Optional standalone components including `coremark` (EEMBC benchmark) and `memtester` (memory stress test) |
| `core/` | Core firmware runtime: CLI shell, logging (`log`), stack backtrace (`backtrace`), kernel image loader (`image`), virtual terminal (`vt`), eFEX parameter parser, and software timers (`os`) |
| `lib/` | Bare-metal libraries: lightweight `stdlib`/`string`/`ctype`/`malloc`, ELF32/64 loader, `FatFS`, and `libfdt` |
| `dts/` | Compile-time device tree headers, `dts/bindings/` YAML validation schemas, and `dts/include/dt-compatible/` inline readers |
| `include/` | Global public headers matching `drivers/`, `core/`, and `lib/` |
| `rust/` | Optional bare-metal Rust FFI wrapper crates and sample applications |
| `scripts/` | Modular GNU Make build scripts (`Makefile.config`, `Makefile.target`, `Makefile.devicetree`, `Makefile.images`, etc.) and Kconfig sources |
| `tools/` | Host build utilities (`mksunxi`, `bin2array`, `bin2asm`, `mkbacktrace`) and prebuilt `dt2c` binary |
| `test/` | Host-side unit tests and QEMU integration test suite |
