---
title: 日志与格式化组件 (Log)
description: SyterKit 分级日志系统、编译期零开销裁剪、每驱动独立阈值与 Rust FFI 非变参日志接口
---

`core/log/`（`log.c`、`format.c`）与 `include/log.h` 提供了带微秒时间戳和 ANSI 颜色高亮的分级日志框架，支持全局日志级别及每个驱动子系统独立的编译期日志过滤。

## 日志输出管线

```mermaid
flowchart LR
    MACROS["pr_err / pr_warn / pr_info / pr_debug / pr_trace"] --> FILTER{"编译期阈值检查<br/>LOG_LEVEL_DEFAULT / DRIVER_LOG_LEVEL"}
    FILTER -- "低于阈值" --> NOP["no_printk() 零代码体积开销"]
    FILTER -- "允许输出" --> PRINTK["printk(level, fmt, ...)"]
    PRINTK --> FMT["format.c 轻量格式化"]
    FMT --> UART["core/uart.c -> 串口输出"]
    FMT -. "CONFIG_VT=y" .-> VT["core/vt.c -> 屏幕同步显示"]
```

## 日志级别定义

| 常量宏 | 数值 | 对应便捷宏 |
| --- | --- | --- |
| `LOG_LEVEL_MUTE` | `0` | 静默关闭所有日志 |
| `LOG_LEVEL_ERROR` | `1` | `pr_err(fmt, ...)` |
| `LOG_LEVEL_WARNING` | `2` | `pr_warn(fmt, ...)` |
| `LOG_LEVEL_INFO` | `3` | `pr_info(fmt, ...)`（默认级别） |
| `LOG_LEVEL_DEBUG` | `4` | `pr_debug(fmt, ...)` |
| `LOG_LEVEL_TRACE` | `5` | `pr_trace(fmt, ...)` |
| `LOG_LEVEL_BACKTRACE` | `6` | 异常回溯专用级别 |

## 核心 API (`include/log.h`)

| 函数签名 | 说明 |
| --- | --- |
| `void printk(int level, const char *fmt, ...)` | 带时间戳与级别前缀的格式化日志输出 |
| `void printk_string(int level, const char *message)` | 非变参日志接口，专供 Rust FFI 等跨语言绑定调用 |
| `void uart_printf(const char *fmt, ...)` | 无前缀直接格式化输出至调试串口 |
| `void set_timer_count(void)` | 同步日志时间戳基准计数器 |

> **驱动级过滤提示**：可通过 `menuconfig` 中各驱动下的 `DRIVER_<SUBSYS>_LOG_*` 选项单独提高某个驱动的日志级别（由 `drivers/log-level.mk` 注入 `DRIVER_LOG_LEVEL` 宏），无需全局打开 `DEBUG_MODE`。
