---
title: Logging & Formatting (Log)
description: Leveled logging, zero-overhead compile-time filtering, per-driver thresholds, and non-variadic Rust FFI logging APIs in SyterKit
---

`core/log/` (`log.c`, `format.c`) and `include/log.h` provide a leveled logging framework with microsecond timestamps and ANSI color highlighting, supporting both a global log level and per-driver compile-time filtering.

## Logging Output Pipeline

```mermaid
flowchart LR
    MACROS["pr_err / pr_warn / pr_info / pr_debug / pr_trace"] --> FILTER{"Compile-time threshold check<br/>LOG_LEVEL_DEFAULT / DRIVER_LOG_LEVEL"}
    FILTER -- "Below threshold" --> NOP["no_printk() zero code-size overhead"]
    FILTER -- "Allowed" --> PRINTK["printk(level, fmt, ...)"]
    PRINTK --> FMT["format.c lightweight formatter"]
    FMT --> UART["core/uart.c -> Serial output"]
    FMT -. "CONFIG_VT=y" .-> VT["core/vt.c -> Mirror to display"]
```

## Log Levels

| Constant Macro | Value | Convenience Macro |
| --- | --- | --- |
| `LOG_LEVEL_MUTE` | `0` | Disables all log output |
| `LOG_LEVEL_ERROR` | `1` | `pr_err(fmt, ...)` |
| `LOG_LEVEL_WARNING` | `2` | `pr_warn(fmt, ...)` |
| `LOG_LEVEL_INFO` | `3` | `pr_info(fmt, ...)` (default level) |
| `LOG_LEVEL_DEBUG` | `4` | `pr_debug(fmt, ...)` |
| `LOG_LEVEL_TRACE` | `5` | `pr_trace(fmt, ...)` |
| `LOG_LEVEL_BACKTRACE` | `6` | Reserved for exception backtraces |

## Core API (`include/log.h`)

| Function Signature | Description |
| --- | --- |
| `void printk(int level, const char *fmt, ...)` | Formatted log output with timestamp and severity prefix |
| `void printk_string(int level, const char *message)` | Non-variadic logging entry point designed for Rust FFI and other cross-language bindings |
| `void uart_printf(const char *fmt, ...)` | Direct formatted output to the debug UART without log prefixes |
| `void set_timer_count(void)` | Synchronizes the base counter used for log timestamps |

> **Per-Driver Filtering**: You can raise the log level of a single driver subsystem through its `DRIVER_<SUBSYS>_LOG_*` option in `menuconfig` (which injects `DRIVER_LOG_LEVEL` via `drivers/log-level.mk`), without enabling `DEBUG_MODE` globally.
