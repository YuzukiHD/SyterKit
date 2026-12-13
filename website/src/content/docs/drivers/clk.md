---
title: CLK (Clock & Reset)
description: CCU clock tree initialization, PLL configuration, dynamic CPU/NPU frequency scaling, and multi-SoC clock driver API
---

`drivers/clk/` handles early Clock Control Unit (CCU) pre-initialization, primary PLL setup (CPUX, DDR, Peri0/Peri1, Video/Display), AHB/APB/MBUS bus dividers, and clock tree diagnostics across supported SoC families.

## Architecture & Multi-SoC Selection

```mermaid
flowchart TB
    APP["Application (main.c)"] --> CORE["drivers/clk/clk.c<br/>Unified weak symbols / common entry"]
    CORE --> SOC["Single SoC implementation selected via Kconfig"]
    SOC --> S1["sun8iw20 / sun8iw21 / sun8iw22"]
    SOC --> S2["sun20iw1 / sun252iw1 / sun252iw2 / sun300iw1"]
    SOC --> S3["sun50iw9 / sun50iw10"]
    SOC --> S4["sun55iw3 / sun55iw6 / sun60iw2 / sun65iw1"]
```

## Initialization Flow

```mermaid
flowchart LR
    A["sunxi_clk_preinit()<br/>(Optional) Early HOSC / critical clock prep"] --> B["sunxi_clk_init()<br/>Switch to safe source -> program PLL_CPU / PLL_PERI / MBUS"]
    B --> C["Wait for PLL lock status"]
    C --> D["Switch CPU/AHB/APB to target PLL"]
    D --> E["sunxi_clk_cpu_set_freq(mhz)<br/>(Optional) Raise CPU frequency after PMU rail setup"]
    E --> F["sunxi_clk_dump()<br/>Log measured PLL and bus frequencies"]
```

## Headers & Kconfig

- **Header**: `<drivers/clk/clk.h>`
- **Kconfig**:
  - `CONFIG_DRIVER_CLK`: enables the clock driver framework and the target SoC's `clk-sun*.c`.
  - `CONFIG_DRIVER_CLK_LOG_*`: configures the per-subsystem log level.
- **DTS Binding**: statically linked per SoC target; peripheral drivers receive clock gate/reset registers via `sunxi_clk_t` from their own DT nodes.

## Key Types

`sunxi_clk_t` describes a peripheral bus clock gate, reset bit, and parent clock rate (populated by DT readers for UART, I2C, SPI, PWM, DMA, SDHCI, etc.):

```c
typedef struct {
	uintptr_t gate_reg_base;
	uint32_t gate_reg_offset;
	uintptr_t rst_reg_base;
	uint32_t rst_reg_offset;
	uint32_t parent_clk;
} sunxi_clk_t;
```

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `void sunxi_clk_preinit(void)` | None | None. Performs early SoC clock setup required before `sunxi_clk_init()`. |
| `void sunxi_clk_init(void)` | None | None. Configures system PLLs, CPU clock, and bus dividers. |
| `int sunxi_clk_cpu_set_freq(uint32_t mhz)` | `mhz` `[in]`: target CPU PLL frequency in MHz (multiple of 24 on supported targets). Raise core voltage before increasing frequency. | `0` on success; negative if frequency is unsupported or PLL failed to lock. |
| `int sunxi_clk_npu_set_freq(uint32_t mhz)` | `mhz` `[in]`: target NPU PLL frequency in MHz (multiple of 24, up to 6144). Call after NPU module clock is enabled and NPU is idle. | `0` on success; `-1` if frequency cannot be synthesized; `-2` if PLL did not lock (clock left unchanged). |
| `void sunxi_clk_reset(void)` | None | None. Restores clock tree to boot defaults. |
| `void sunxi_clk_dump(void)` | None | None. Logs current PLL and bus clock frequencies via `printk`. |

## Usage Example

```c
#include <drivers/clk/clk.h>
#include <drivers/serial/serial.h>
#include <log.h>

int board_clock_setup(void)
{
	sunxi_clk_preinit();
	sunxi_clk_init();

	/* Optional: raise CPU PLL to 1200 MHz after PMU core rail is set */
	if (sunxi_clk_cpu_set_freq(1200) != 0) {
		pr_err("CLK: failed to set CPU PLL to 1200 MHz\n");
		return -1;
	}

	sunxi_clk_dump();
	return 0;
}
```
