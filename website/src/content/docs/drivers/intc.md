---
title: INTC (GIC / PLIC / CLIC)
description: Unified interrupt dispatch, handler registration, and enable/disable API across ARM GIC-400 and RISC-V PLIC / XuanTie CLIC
---

`drivers/intc/` provides a unified interrupt registration and dispatch layer for ARM and RISC-V targets across three hardware interrupt controllers:

- **ARM GIC-400** (`drivers/intc/gic.c`, `compatible = "arm,gic-400"`)
- **RISC-V PLIC** (`drivers/intc/plic.c`, `compatible = "allwinner,sunxi-plic"`)
- **XuanTie C900 CLIC** (`drivers/intc/clic.c`, `compatible = "thead,c900-clic"`)

## Interrupt Dispatch Architecture

```mermaid
flowchart TB
    EXT["Peripheral IRQ Lines (USB / DMA / Timer / UART)"] --> HW{"Interrupt Controller"}
    HW -- "ARM" --> GIC["GIC-400 (gic.c)<br/>Distributor + CPU Interface"]
    HW -- "RISC-V (Platform)" --> PLIC["PLIC (plic.c)<br/>Claim / Complete"]
    HW -- "RISC-V (XuanTie Core)" --> CLIC["CLIC (clic.c)<br/>Low-Latency Vectored IRQ"]
    GIC --> DISP["Unified API intc.h<br/>irq_install_handler / intc_handle_irq"]
    PLIC --> DISP
    CLIC --> DISP
    DISP --> CB["Registered Driver ISR<br/>handle_irq(void *data)"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/intc/intc.h>` plus the architecture controller header:
  - ARM: `<drivers/intc/gic.h>`, `<dt-compatible/gic-dt.h>`
  - RISC-V PLIC: `<drivers/intc/plic.h>`, `<dt-compatible/plic-dt.h>`
  - RISC-V CLIC: `<drivers/intc/clic.h>`, `<dt-compatible/clic-dt.h>`
- **Kconfig**:
  - `CONFIG_DRIVER_INTC`: enables the interrupt subsystem.
  - `CONFIG_DRIVER_GIC` / `CONFIG_DRIVER_PLIC` / `CONFIG_DRIVER_CLIC`: selects the target controller backend.
- **DTS Bindings**: `arm,gic-400`, `allwinner,sunxi-plic`, `thead,c900-clic`.

## API Reference

### Common IRQ Interfaces (`intc.h`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `void irq_install_handler(int irq, interrupt_handler_t handle_irq, void *data)` | `irq` `[in]`: IRQ number; `handle_irq` `[in]`: `void (*)(void *)` handler; `data` `[in]`: user context pointer passed to handler. | None. Registers callback in active controller table. |
| `void irq_free_handler(int irq)` | `irq` `[in]`: IRQ number. | None. Clears handler registration. |
| `int irq_enable(int irq_no)` | `irq_no` `[in]`: IRQ number. | `0` on success, negative if out of range or controller uninitialized. |
| `int irq_disable(int irq_no)` | `irq_no` `[in]`: IRQ number. | `0` on success, negative on error. |
| `bool intc_handle_irq(unsigned long cause)` | `cause` `[in]`: RISC-V trap cause (interrupt bit cleared). | `true` if handled by configured controller, `false` otherwise. |

### Controller Lifecycle Interfaces

| Controller | Functions | Inputs | Outputs / Return |
| --- | --- | --- | --- |
| GIC (ARM) | `sunxi_gic_startup(void)` / `sunxi_gic_init(sunxi_gic_t *gic)` / `sunxi_gic_exit(sunxi_gic_t *gic)` | `gic` `[in,out]`: populated by `sunxi_gic_dt_read_alias()` (or none for `startup`). | `DRIVER_OK` (`0`) on success, negative on error. `sunxi_gic_startup()` loads DTS and enables CPU interrupts. |
| PLIC (RISC-V) | `sunxi_plic_startup(void)` / `sunxi_plic_init(sunxi_plic_t *plic)` / `sunxi_plic_exit(sunxi_plic_t *plic)` | `plic` `[in,out]`: populated by `sunxi_plic_dt_read_alias()` (or none for `startup`). | `DRIVER_OK` (`0`) on success, negative on error. |
| CLIC (RISC-V) | `sunxi_clic_startup(void)` / `sunxi_clic_init(sunxi_clic_t *clic)` / `sunxi_clic_exit(sunxi_clic_t *clic)` | `clic` `[in,out]`: populated by `sunxi_clic_dt_read_alias()` (or none for `startup`). | `DRIVER_OK` (`0`) on success, negative on error. |
| Architecture Hooks | `arch_interrupt_init(void)` / `arch_interrupt_exit(void)` | None. | `0` on success, negative on error. |

## Usage Example

```c
#include <drivers/intc/intc.h>
#include <drivers/intc/plic.h> /* or gic.h / clic.h */
#include <log.h>

static volatile uint32_t irq_hits;

static void my_peripheral_isr(void *ctx)
{
	uint32_t *counter = (uint32_t *)ctx;
	(*counter)++;
	/* Clear peripheral interrupt pending bit here */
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

	/* Later: tear down */
	/* irq_disable(peripheral_irq); irq_free_handler(peripheral_irq); */
	return DRIVER_OK;
}
```
