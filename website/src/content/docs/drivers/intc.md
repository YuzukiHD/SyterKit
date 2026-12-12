---
title: INTC 中断控制器驱动 (GIC / PLIC / CLIC)
description: 统一封装 ARM GIC-400 与 RISC-V PLIC / XuanTie CLIC 中断分发、回调注册与使能 API
---

`drivers/intc/` 为 ARM 与 RISC-V 平台提供统一的中断注册与分发抽象，底层分别实现三种硬件中断控制器：
- **ARM GIC-400**（`drivers/intc/gic.c`，`compatible = "arm,gic-400"`）
- **RISC-V PLIC**（`drivers/intc/plic.c`，`compatible = "allwinner,sunxi-plic"`）
- **XuanTie C900 CLIC**（`drivers/intc/clic.c`，`compatible = "thead,c900-clic"`）

## 中断分发架构图

```mermaid
flowchart TB
    EXT["外设中断信号 (USB / DMA / Timer / UART)"] --> HW{"硬件中断控制器"}
    HW -- "ARM32" --> GIC["GIC-400 (gic.c)<br/>Distributor + CPU Interface"]
    HW -- "RISC-V (平台级)" --> PLIC["PLIC (plic.c)<br/>Claim / Complete"]
    HW -- "RISC-V (XuanTie 核内)" --> CLIC["CLIC (clic.c)<br/>低延迟向量中断"]
    GIC --> DISP["统一接口 intc.h<br/>irq_install_handler / intc_handle_irq"]
    PLIC --> DISP
    CLIC --> DISP
    DISP --> CB["驱动注册的 ISR 回调<br/>handle_irq(void *data)"]
```

## Kconfig 配置

- `CONFIG_DRIVER_INTC`：中断子系统总开关
- `CONFIG_DRIVER_GIC` / `CONFIG_DRIVER_PLIC` / `CONFIG_DRIVER_CLIC`：选择对应硬件控制器

## 核心 API 参考 (`include/drivers/intc/intc.h`, `gic.h`, `plic.h`, `clic.h`)

| 函数签名 | 说明 |
| --- | --- |
| `int arch_interrupt_init(void)` / `int arch_interrupt_exit(void)` | 初始化或关闭当前架构中断子系统 |
| `void irq_install_handler(int irq, interrupt_handler_t handle_irq, void *data)` | 为指定中断号注册 ISR 回调函数与上下文指针 |
| `void irq_free_handler(int irq)` | 注销指定中断号的处理函数 |
| `int irq_enable(int irq_no)` / `int irq_disable(int irq_no)` | 使能或屏蔽单个外部中断线 |
| `bool intc_handle_irq(unsigned long cause)` | 通用中断分发入口（从异常上下文调用） |
| `int sunxi_gic_init(sunxi_gic_t *gic)` / `sunxi_gic_startup(void)` / `sunxi_gic_cpu_interface_init(int cpu)` | GIC-400 初始化与多核 CPU 接口启用 |
| `int sunxi_plic_init(sunxi_plic_t *plic)` / `sunxi_plic_exit(sunxi_plic_t *plic)` | RISC-V PLIC 初始化与关闭 |
| `int sunxi_clic_init(sunxi_clic_t *clic)` / `sunxi_clic_startup(void)` / `sunxi_clic_exit(sunxi_clic_t *clic)` | XuanTie CLIC 初始化与启动 |
