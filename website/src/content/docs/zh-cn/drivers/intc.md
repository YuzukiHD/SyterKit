---
title: INTC 中断控制器驱动 (GIC / PLIC / CLIC)
description: 统一封装 ARM GIC-400 与 RISC-V PLIC / XuanTie CLIC 中断分发、回调注册与使能 API
---

`drivers/intc/` 为 ARM 与 RISC-V 平台提供统一的中断注册与分发接口，底层分别支持三种硬件中断控制器：

- **ARM GIC-400**（`drivers/intc/gic.c`，`compatible = "arm,gic-400"`）
- **RISC-V PLIC**（`drivers/intc/plic.c`，`compatible = "allwinner,sunxi-plic"`）
- **XuanTie C900 CLIC**（`drivers/intc/clic.c`，`compatible = "thead,c900-clic"`）

## 中断分发架构图

```mermaid
flowchart TB
    EXT["外设中断信号 (USB / DMA / Timer / UART)"] --> HW{"硬件中断控制器"}
    HW -- "ARM" --> GIC["GIC-400 (gic.c)<br/>Distributor + CPU Interface"]
    HW -- "RISC-V (平台级)" --> PLIC["PLIC (plic.c)<br/>Claim / Complete"]
    HW -- "RISC-V (XuanTie 核内)" --> CLIC["CLIC (clic.c)<br/>低延迟向量中断"]
    GIC --> DISP["统一接口 intc.h<br/>irq_install_handler / intc_handle_irq"]
    PLIC --> DISP
    CLIC --> DISP
    DISP --> CB["驱动注册的 ISR 回调<br/>handle_irq(void *data)"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/intc/intc.h>` 及对应架构控制器头文件：
  - ARM：`<drivers/intc/gic.h>`、`<dt-compatible/gic-dt.h>`
  - RISC-V PLIC：`<drivers/intc/plic.h>`、`<dt-compatible/plic-dt.h>`
  - RISC-V CLIC：`<drivers/intc/clic.h>`、`<dt-compatible/clic-dt.h>`
- **Kconfig**：
  - `CONFIG_DRIVER_INTC`：中断子系统总开关
  - `CONFIG_DRIVER_GIC` / `CONFIG_DRIVER_PLIC` / `CONFIG_DRIVER_CLIC`：选择对应硬件控制器
- **DTS 绑定**：`arm,gic-400`、`allwinner,sunxi-plic`、`thead,c900-clic`

## API 参考

### 通用中断接口（`intc.h`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `void irq_install_handler(int irq, interrupt_handler_t handle_irq, void *data)` | `irq` `[in]`：中断号；`handle_irq` `[in]`：`void (*)(void *)` 回调；`data` `[in]`：传入回调的上下文指针。 | 无。向当前控制器中断表注册处理函数。 |
| `void irq_free_handler(int irq)` | `irq` `[in]`：中断号。 | 无。注销处理函数。 |
| `int irq_enable(int irq_no)` | `irq_no` `[in]`：中断号。 | 成功返回 `0`；越界或控制器未初始化返回负值。 |
| `int irq_disable(int irq_no)` | `irq_no` `[in]`：中断号。 | 成功返回 `0`，失败返回负值。 |
| `bool intc_handle_irq(unsigned long cause)` | `cause` `[in]`：RISC-V 异常原因号（已清除中断位）。 | 由当前控制器完成分发返回 `true`，否则返回 `false`。 |

### 控制器生命周期接口

| 控制器 | 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- | --- |
| GIC (ARM) | `sunxi_gic_startup(void)` / `sunxi_gic_init(sunxi_gic_t *gic)` / `sunxi_gic_exit(sunxi_gic_t *gic)` | `gic` `[in,out]`（经 `sunxi_gic_dt_read_alias()` 填充；`startup` 无参）。 | 成功返回 `DRIVER_OK`（`0`），失败返回负值。`startup` 自动读取设备树并开启 CPU 中断。 |
| PLIC (RISC-V) | `sunxi_plic_startup(void)` / `sunxi_plic_init(sunxi_plic_t *plic)` / `sunxi_plic_exit(sunxi_plic_t *plic)` | `plic` `[in,out]`（经 `sunxi_plic_dt_read_alias()` 填充；`startup` 无参）。 | 成功返回 `DRIVER_OK`（`0`），失败返回负值。 |
| CLIC (RISC-V) | `sunxi_clic_startup(void)` / `sunxi_clic_init(sunxi_clic_t *clic)` / `sunxi_clic_exit(sunxi_clic_t *clic)` | `clic` `[in,out]`（经 `sunxi_clic_dt_read_alias()` 填充；`startup` 无参）。 | 成功返回 `DRIVER_OK`（`0`），失败返回负值。 |
| 架构钩子 | `arch_interrupt_init(void)` / `arch_interrupt_exit(void)` | 无。 | 成功返回 `0`，失败返回负值。 |

## 使用示例

```c
#include <drivers/intc/intc.h>
#include <drivers/intc/plic.h> /* ARM 请改为 gic.h，CLIC 请改为 clic.h */
#include <log.h>

static volatile uint32_t irq_hits;

static void my_peripheral_isr(void *ctx)
{
	uint32_t *counter = (uint32_t *)ctx;
	(*counter)++;
	/* 在此处清除外设自身的中断挂起标志 */
}

int intc_demo(int peripheral_irq)
{
	if (sunxi_plic_startup() != DRIVER_OK) {
		pr_err("PLIC: startup failed\n");
		return -1;
	}

	irq_install_handler(peripheral_irq, my_peripheral_isr, (void *)&irq_hits);
	if (irq_enable(peripheral_irq) != 0)
		return -1;

	/* 退出时执行：irq_disable(peripheral_irq); irq_free_handler(peripheral_irq); */
	return DRIVER_OK;
}
```
