---
title: Core Services & Libraries (Core & Lib)
description: Responsibilities and interactions between SyterKit's core/ runtime services and lib/ bare-metal libraries
---

`core/` and `lib/` form SyterKit's bare-metal runtime foundation, providing logging, an interactive CLI, image loaders, filesystem support, dynamic memory allocation, and exception handling for board applications.

## Module Interactions

```mermaid
flowchart TB
    subgraph Core["core/ Core Runtime"]
        UART["core/uart.c<br/>Console UART Bridge"]
        LOG["core/log/<br/>Leveled Logging printk / format"]
        VT["core/vt.c<br/>XRGB8888 Framebuffer ANSI Terminal"]
        CLI["core/cli/<br/>Interactive Shell & Built-in Commands"]
        BT["core/backtrace/<br/>Minimal / Full Stack Backtrace"]
        IMG["core/image/<br/>zImage / uImage / bImage"]
        EFEX["core/efex.c & efex_param.c<br/>eFEX Parameter Parser & Writeback"]
        FDTW["core/fdt_wrapper.c<br/>FDT Dump / Resize / Overlay Wrapper"]
        OS["core/os.c<br/>Lightweight Software Timer Scheduler"]
    end

    subgraph Lib["lib/ Bare-Metal Libraries"]
        STD["stdlib / string / ctype / malloc"]
        ELF["lib/elf/<br/>ELF32 & ELF64 Loader"]
        FAT["lib/fatfs/<br/>ChaN FatFS Filesystem"]
        FDT["lib/fdt/<br/>Standard libfdt"]
    end

    LOG --> UART
    LOG -. "CONFIG_VT mirror output" .-> VT
    CLI --> UART
    CLI --> LOG
    FDTW --> FDT
    IMG --> LOG
    EFEX --> LOG
```

## Subsystems & Documentation

- **Interactive CLI**: See [CLI Shell Component](/components/cli/)
- **Leveled Logging & Formatting**: See [Logging & Formatting (Log)](/components/log/)
- **Exception Stack Backtrace**: See [Stack Backtrace](/components/backtrace/)
- **Kernel Image Loading**: See [Kernel Image Loader](/components/image-loader/)
- **Framebuffer Virtual Terminal**: See [Virtual Terminal (VT)](/components/vt/)
- **Core Libraries (ELF / FatFS / libfdt / Malloc)**: See [Bare-Metal Libraries](/components/lib/)
- **Lightweight Software Timer (`include/os.h`)**: Provides `timer_create()`, `timer_start()`, and `timer_handle()` to dispatch periodic callbacks from the main loop tick over a singly linked list.
