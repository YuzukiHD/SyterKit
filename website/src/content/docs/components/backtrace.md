---
title: 异常调用栈回溯 (Backtrace)
description: SyterKit 在 ARM32 与 RISC-V 下的异常栈帧展开、符号表注入与调用链打印机制
---

`core/backtrace/` 配合 `arch/*/backtrace.c` 和主机工具 `tools/mkbacktrace`，在发生未定义指令、数据中止或手动调用 `dump_stack()` 时自动展开栈帧并打印调用链。

## 回溯模式对比

| 模式 | 实现文件 | 特点与资源占用 |
| --- | --- | --- |
| **极简模式 (Min)** | `core/backtrace/backtrace-min.c` | 仅打印 PC 地址列表，SRAM 占用极小，适合用主机 `addr2line` 离线解析 |
| **完整符号模式 (Full)** | `core/backtrace/backtrace-full.c` | 配合 `tools/mkbacktrace` 将函数名与偏移注入镜像，串口直接打印可读函数符号 |

## 执行流程

```mermaid
flowchart LR
    EXC["CPU 异常触发 / 调用 dump_stack()"] --> CTX["捕获 struct backtrace_context<br/>(pc / sp / fp / lr)"]
    CTX --> UNWIND["架构相关栈帧展开<br/>arch/arm 或 arch/riscv32/64"]
    UNWIND --> BEGIN["backtrace_print_begin()"]
    BEGIN --> FRAME["循环调用 backtrace_print_frame(addr)"]
    FRAME --> END["backtrace_print_end()"]
```

## 核心结构体与 API (`include/backtrace.h`)

```c
struct backtrace_context {
    uintptr_t pc;
    uintptr_t sp;
    uintptr_t fp;
    uintptr_t lr;
};
```

| 函数签名 | 功能说明 |
| --- | --- |
| `int dump_stack(void)` | 捕获当前调用者上下文并打印完整调用栈 |
| `int backtrace(char *pc, long *sp, char *lr)` | 从指定 `pc`/`sp`/`lr` 开始展开并打印调用栈 |
| `int backtrace_from_context(const struct backtrace_context *context)` | 从完整保存的帧指针上下文展开调用栈 |
| `void backtrace_print_begin(void)` / `backtrace_print_frame(uintptr_t address)` / `backtrace_print_end(void)` | 格式化输出单次调用栈的生命周期钩子 |

> 当 `CONFIG_BACKTRACE` 未启用时，上述所有接口在头文件中均展开为零开销空宏。
