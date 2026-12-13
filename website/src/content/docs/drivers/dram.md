---
title: DRAM Controller
description: DDR2/DDR3/LPDDR4/LPDDR5 controller initialization, 32-word parameter tables, DTS binding, API reference, and usage example
---

`drivers/dram/` initializes external DRAM controllers and PHYs across 13 supported SoC families, covering ZQ impedance calibration, read/write training, and automatic capacity detection for Boot0 / SPL and eFEX firmware images.

## Architecture & Supported SoCs

```mermaid
flowchart TB
    DTS["board.dts: allwinner,sunxi-dram<br/>allwinner,dram-parameters (32 words)"] --> READER["dts/include/dt-compatible/dram-dt.h<br/>sunxi_dram_dt_read_alias()"]
    READER --> COMMON["drivers/dram/dram.c<br/>sunxi_dram_init() / sunxi_get_dram_size()"]
    COMMON --> SOC["Compile-time linked SoC DRAM driver"]
    SOC --> G1["sun8iw20 / sun8iw21 / sun8iw22"]
    SOC --> G2["sun20iw1 / sun252iw1 / sun300iw1"]
    SOC --> G3["sun50iw9 / sun50iw10"]
    SOC --> G4["sun55iw3 / sun55iw6 / sun60iw2 / sun65iw1"]
```

## Initialization Flow

```mermaid
flowchart LR
    A["Read 32-word dram_para<br/>(from DTS or eFEX param block)"] --> B["Configure DRAM PLL & MBUS clocks"]
    B --> C["Initialize MCTL_COM / MCTL_CTL / MCTL_PHY"]
    C --> D["Run ZQ Calibration & DQS Gate/Read/Write Training"]
    D --> E["Detect physical capacity (MB) & verify R/W"]
    E --> F["Return valid DRAM size (MB), or 0 on failure"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/dram/dram.h>`, `<dt-compatible/dram-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_DRAM`
- **DTS Binding**: `dts/bindings/memory/allwinner,sunxi-dram.yaml` (`compatible = "allwinner,sunxi-dram"`). The `allwinner,dram-parameters` property holds up to 32 `uint32_t` words interpreted by the linked SoC driver (can also be overridden via [eFEX runtime parameters](/architecture/efex-param/)).
- **DT Reader**: `dts/include/dt-compatible/dram-dt.h`

## Key Types

`sunxi_dram_t` holds:

- `parameters[SUNXI_DRAM_MAX_PARAM_WORDS]` and `parameter_count`: populated by `sunxi_dram_dt_read_alias()` from `allwinner,dram-parameters`.
- `memory_base` / `memory_size`: CPU-visible DRAM window.
- `power` (`sunxi_dram_power_t`): optional board-supplied [PMU](/drivers/pmu/) handles (`power.vdd_sys`, `power.ddr`); DTS never resolves PMU pointers, so applications assign them before calling `sunxi_dram_init()`.
- `size`: detected DRAM size updated after training.

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_dram_dt_read_alias(sunxi_dram_t *dram, const char *alias)` | `alias` `[in]`: DTS alias (e.g. `"dram0"`). | `dram` `[out]`: populated DRAM parameter words, register windows, and base address. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `uint32_t sunxi_dram_init(sunxi_dram_t *dram)` | `dram` `[in,out]`: DRAM descriptor with parameters (and optional `dram->power.*` PMU pointers). | Initializes & trains DRAM, updates `dram->size` and trained `dram->parameters`. Returns detected DRAM size in **MB** (non-zero on success), or `0` on failure. |
| `uint32_t sunxi_get_dram_size(const sunxi_dram_t *dram)` | `dram` `[in]`: initialized DRAM instance. | Detected DRAM size in **MB** (matching the active SoC driver's reporting unit; check `dram->memory_size` for byte window). |

## Usage Example

```c
#include <drivers/dram/dram.h>
#include <dt-compatible/dram-dt.h>
#include <log.h>
#include <malloc.h>

int board_dram_setup(axp_pmu_t *ddr_pmu)
{
	static sunxi_dram_t dram;

	if (sunxi_dram_dt_read_alias(&dram, "dram0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	/* Attach PMU rail handle when required by the target SoC */
	dram.power.ddr = ddr_pmu;

	uint32_t size_mb = sunxi_dram_init(&dram);
	if (size_mb == 0U) {
		pr_err("DRAM: training failed\n");
		return -1;
	}

	pr_info("DRAM: %u MB ready at 0x%lx\n", size_mb, (unsigned long)dram.memory_base);
	if (!dram.memory_size)
		dram.memory_size = (size_t)size_mb * 1024U * 1024U;
	return malloc_init(dram.memory_base, dram.memory_size);
}
```
