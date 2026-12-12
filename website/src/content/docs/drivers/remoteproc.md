---
title: RemoteProc 异构多核驱动
description: 全志异构协处理器 (E907 / C906 / HiFi4 DSP / AR100 / A27L2) 固件加载、地址重映射与启停控制
---

`drivers/remoteproc/` 实现了异构多核（AMP）协处理器管理框架，支持从存储介质或内存缓冲区加载 ELF32/BIN 固件（含虚拟地址到物理地址重映射），控制协处理器的复位、SRAM 映射、启动向量配置与释放运行。

## 异构协处理器支持矩阵与架构图

```mermaid
flowchart TB
    APP["AMP 引导应用 (load_e907 / syter_amp)"] --> CORE["drivers/remoteproc/remoteproc.c<br/>通用加载/准备/启动流程"]
    CORE --> ELF["lib/elf/elf32.c<br/>ELF32 段加载与 VA->PA 重映射"]
    CORE --> OPS["SoC 专有 sunxi_remoteproc_ops"]
    OPS --> S1["rproc-sun8iw21.c -> XuanTie E907"]
    OPS --> S2["rproc-sun8iw20.c -> HiFi4 DSP / XuanTie C906"]
    OPS --> S3["rproc-sun20iw1.c -> HiFi4 DSP"]
    OPS --> S4["rproc-sun300iw1.c -> Andes A27L2"]
    OPS --> S5["rproc-sun50iw10.c -> AR100 (OpenRISC)"]
    OPS --> S6["rproc-sun55iw3.c -> XuanTie E906"]
```

## 协处理器启动时序

```mermaid
flowchart LR
    A["sunxi_remoteproc_reset(&rproc)<br/>保持协处理器复位态"] --> B["sunxi_remoteproc_prepare(&rproc)<br/>打开时钟、SRAM 重映射与地址空间"]
    B --> C["sunxi_remoteproc_load() 或<br/>sunxi_remoteproc_load_buffer()<br/>解析 ELF/BIN 并刷出 D-Cache"]
    C --> D["sunxi_remoteproc_start(&rproc)<br/>写入复位向量并解除核心复位"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_REMOTEPROC`、`CONFIG_DRIVER_REMOTEPROC_SUN8IW20_C906`
- **DTS 绑定**：`dts/bindings/remoteproc/allwinner,sunxi-remoteproc.yaml`
- **DT 读取器**：`dts/include/dt-compatible/remoteproc-dt.h`

## 核心 API 参考 (`include/drivers/remoteproc/remoteproc.h`)

| 函数签名 | 说明 |
| --- | --- |
| `int sunxi_remoteproc_reset(sunxi_remoteproc_t *remoteproc)` | 将目标协处理器置于复位状态 |
| `int sunxi_remoteproc_prepare(sunxi_remoteproc_t *remoteproc)` | 准备目标协处理器时钟、总线与内存重映射窗口 |
| `int sunxi_remoteproc_load(sunxi_remoteproc_t *remoteproc)` | 按结构体中预配置的固件指针与格式（ELF/RAW）加载固件 |
| `int sunxi_remoteproc_load_buffer(sunxi_remoteproc_t *remoteproc, const void *firmware, size_t size)` | 从指定内存缓冲区加载协处理器固件 |
| `int sunxi_remoteproc_start(sunxi_remoteproc_t *remoteproc)` | 写入入口向量并释放复位，启动协处理器运行 |
| `void sunxi_remoteproc_dump(const sunxi_remoteproc_t *remoteproc)` | 打印协处理器状态、入口地址与关键控制寄存器 |
