---
title: 核心子系统 (Core & Lib)
description: SyterKit core/ 运行时服务与 lib/ 裸机基础库的功能划分与协作关系
---

`core/` 与 `lib/` 构成 SyterKit 的裸机运行时底座，为板卡应用提供日志、命令行、镜像解析、文件系统、动态内存与异常处理能力。

## 模块协作关系图

```mermaid
flowchart TB
    subgraph Core["core/ 核心运行时"]
        UART["core/uart.c<br/>控制台串口桥接"]
        LOG["core/log/<br/>分级日志 printk / format"]
        VT["core/vt.c<br/>XRGB8888 帧缓冲 ANSI 终端"]
        CLI["core/cli/<br/>交互式 Shell 与内置命令"]
        BT["core/backtrace/<br/>极简/完整调用栈回溯"]
        IMG["core/image/<br/>zImage / uImage / bImage"]
        EFEX["core/efex.c & efex_param.c<br/>eFEX 参数表解析与回写"]
        FDTW["core/fdt_wrapper.c<br/>FDT 打印/扩容/Overlay 封装"]
        OS["core/os.c<br/>轻量级软件定时器调度"]
    end

    subgraph Lib["lib/ 裸机基础库"]
        STD["stdlib / string / ctype / malloc"]
        ELF["lib/elf/<br/>ELF32 & ELF64 加载器"]
        FAT["lib/fatfs/<br/>ChaN FatFS 文件系统"]
        FDT["lib/fdt/<br/>标准 libfdt"]
    end

    LOG --> UART
    LOG -. "CONFIG_VT 镜像输出" .-> VT
    CLI --> UART
    CLI --> LOG
    FDTW --> FDT
    IMG --> LOG
    EFEX --> LOG
```

## 子系统清单与详细文档链接

- **交互式命令行**：详见 [CLI 交互式 Shell 组件](/zh-cn/components/cli/)
- **分级日志与格式化**：详见 [日志与格式化组件 (Log)](/zh-cn/components/log/)
- **异常调用栈回溯**：详见 [异常调用栈回溯 (Backtrace)](/zh-cn/components/backtrace/)
- **内核镜像加载**：详见 [内核镜像加载器 (Image Loader)](/zh-cn/components/image-loader/)
- **帧缓冲虚拟终端**：详见 [虚拟文本终端 (VT)](/zh-cn/components/vt/)
- **基础库（ELF / FatFS / libfdt / Malloc）**：详见 [基础库文档](/zh-cn/components/lib/)
- **轻量软件定时器 (`include/os.h`)**：提供 `timer_create()`、`timer_start()`、`timer_handle()`，基于单向链表在主循环 tick 中调度周期性回调任务。
