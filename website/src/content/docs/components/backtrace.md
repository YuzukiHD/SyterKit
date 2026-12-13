---
title: Exception Stack Backtrace
description: Stack frame unwinding, symbol table injection, and call trace printing for ARM32 and RISC-V in SyterKit
---

`core/backtrace/` works together with `arch/*/backtrace.c` and the host tool `tools/mkbacktrace` to unwind stack frames and print call chains when an undefined instruction, data abort, or manual `dump_stack()` call occurs.

## Backtrace Modes

| Mode | Implementation File | Characteristics & Footprint |
| --- | --- | --- |
| **Minimal Mode (Min)** | `core/backtrace/backtrace-min.c` | Prints only raw PC addresses with minimal SRAM footprint; suitable for offline symbolization via host `addr2line` |
| **Full Symbol Mode (Full)** | `core/backtrace/backtrace-full.c` | Works with `tools/mkbacktrace` to embed function names and offsets into the image, printing readable symbols directly over UART |

## Execution Flow

```mermaid
flowchart LR
    EXC["CPU exception / dump_stack() call"] --> CTX["Capture struct backtrace_context<br/>(pc / sp / fp / lr)"]
    CTX --> UNWIND["Architecture-specific stack unwind<br/>arch/arm or arch/riscv32/64"]
    UNWIND --> BEGIN["backtrace_print_begin()"]
    BEGIN --> FRAME["Loop backtrace_print_frame(addr)"]
    FRAME --> END["backtrace_print_end()"]
```

## Core Structure & API (`include/backtrace.h`)

```c
struct backtrace_context {
    uintptr_t pc;
    uintptr_t sp;
    uintptr_t fp;
    uintptr_t lr;
};
```

| Function Signature | Description |
| --- | --- |
| `int dump_stack(void)` | Captures the current caller context and prints the call stack |
| `int backtrace(char *pc, long *sp, char *lr)` | Unwinds and prints the call stack starting from the given `pc`/`sp`/`lr` |
| `int backtrace_from_context(const struct backtrace_context *context)` | Unwinds the call stack from a saved frame-pointer context |
| `void backtrace_print_begin(void)` / `backtrace_print_frame(uintptr_t address)` / `backtrace_print_end(void)` | Lifecycle hooks for formatting a single backtrace output |

> When `CONFIG_BACKTRACE` is disabled, all interfaces above expand to zero-overhead empty macros in the header.
