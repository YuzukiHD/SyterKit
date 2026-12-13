---
title: 组件总览
description: SyterKit 可选功能组件 (components/) 与核心运行时组件说明
---

SyterKit 将可复用的上层能力分为两类：**独立外部组件（`components/`）**与**核心运行时组件（`core/` 与 `lib/`）**，均可按需通过 Kconfig 开关裁剪并静态链接进应用。

## 组件全景图

```mermaid
flowchart LR
    subgraph External["components/ 独立测试与基准组件"]
        CM["CoreMark (EEMBC)<br/>CPU 标量算力基准"]
        MT["Memtester 4.6.0<br/>DRAM 稳定性与位翻转压力测试"]
    end

    subgraph Runtime["core/ 核心运行时组件"]
        CLI["CLI Shell (msh)<br/>命令行编辑/历史/内置命令"]
        LOG["Log & Format<br/>分级日志与格式化输出"]
        BT["Backtrace<br/>异常调用栈回溯"]
        IMG["Image Loader<br/>zImage / uImage / bImage"]
        VT["Virtual Terminal (VT)<br/>帧缓冲 ANSI 彩色终端"]
    end

    subgraph BaseLib["lib/ 基础库组件"]
        ELF["ELF32 / ELF64 Loader"]
        FAT["FatFS 文件系统"]
        FDT["libfdt & fdt_wrapper"]
        MEM["TLSF / Malloc & Stdlib"]
    end
```

## 组件索引

| 组件 | 源码目录 | 独立文档 |
| --- | --- | --- |
| **CoreMark** | `components/coremark/` | [CoreMark 性能基准组件](/zh-cn/components/coremark/) |
| **Memtester** | `components/memtester/` | [Memtester 内存测试组件](/zh-cn/components/memtester/) |
| **CLI Shell** | `core/cli/` | [CLI 交互式 Shell 组件](/zh-cn/components/cli/) |
| **Log & Format** | `core/log/` | [日志与格式化组件 (Log)](/zh-cn/components/log/) |
| **Backtrace** | `core/backtrace/` | [异常调用栈回溯 (Backtrace)](/zh-cn/components/backtrace/) |
| **Image Loader** | `core/image/` | [内核镜像加载器 (Image Loader)](/zh-cn/components/image-loader/) |
| **Virtual Terminal (VT)** | `core/vt.c` | [虚拟文本终端 (VT)](/zh-cn/components/vt/) |
| **基础库 (ELF/FatFS/FDT/Malloc)** | `lib/` | [基础库文档](/zh-cn/components/lib/) |
