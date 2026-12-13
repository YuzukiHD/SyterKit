---
title: Components Overview
description: Overview of SyterKit optional components (components/) and core runtime components
---

SyterKit organizes reusable higher-level capabilities into two categories: **standalone external components (`components/`)** and **core runtime components (`core/` and `lib/`)**. Each component can be enabled selectively via Kconfig and statically linked into applications.

## Component Landscape

```mermaid
flowchart LR
    subgraph External["components/ Standalone Test & Benchmark Components"]
        CM["CoreMark (EEMBC)<br/>CPU scalar compute benchmark"]
        MT["Memtester 4.6.0<br/>DRAM stability and bit-flip stress test"]
    end

    subgraph Runtime["core/ Core Runtime Components"]
        CLI["CLI Shell (msh)<br/>Line editing / history / built-in commands"]
        LOG["Log & Format<br/>Leveled logging and formatted output"]
        BT["Backtrace<br/>Exception call stack unwinding"]
        IMG["Image Loader<br/>zImage / uImage / bImage"]
        VT["Virtual Terminal (VT)<br/>Framebuffer ANSI color console"]
    end

    subgraph BaseLib["lib/ Base Library Components"]
        ELF["ELF32 / ELF64 Loader"]
        FAT["FatFS Filesystem"]
        FDT["libfdt & fdt_wrapper"]
        MEM["TLSF / Malloc & Stdlib"]
    end
```

## Component Index

| Component | Source Directory | Documentation |
| --- | --- | --- |
| **CoreMark** | `components/coremark/` | [CoreMark Benchmark](/components/coremark/) |
| **Memtester** | `components/memtester/` | [Memtester Memory Test](/components/memtester/) |
| **CLI Shell** | `core/cli/` | [CLI Interactive Shell](/components/cli/) |
| **Log & Format** | `core/log/` | [Logging & Formatting (Log)](/components/log/) |
| **Backtrace** | `core/backtrace/` | [Exception Stack Backtrace](/components/backtrace/) |
| **Image Loader** | `core/image/` | [Kernel Image Loader](/components/image-loader/) |
| **Virtual Terminal (VT)** | `core/vt.c` | [Virtual Terminal (VT)](/components/vt/) |
| **Base Libraries (ELF/FatFS/FDT/Malloc)** | `lib/` | [Base Libraries](/components/lib/) |
