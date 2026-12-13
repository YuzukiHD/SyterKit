---
title: PSRAM Controller
description: SIP and external SQPI / OPI PSRAM controller initialization, calibration, capacity detection, API reference, and usage example
---

`drivers/psram/` supports SoCs with in-package (SIP) or external PSRAM (such as `sun252iw1` / V861 and `sun252iw2` / F101), handling SQPI / OPI PSRAM controller and PHY initialization, read/write calibration, and capacity detection.

## Architecture & Initialization Flow

```mermaid
flowchart LR
    DTS["board.dts<br/>allwinner,sun252iw1-sqpi-psram<br/>allwinner,sunxi-psram"] --> DTR["psram-dt.h / psram-sqpi-dt.h"]
    DTR --> CORE["drivers/psram/psram.c<br/>sunxi_psram_init()"]
    CORE --> SOC["SoC Implementation<br/>psram-sun252iw1.c / psram-sun252iw2.c"]
    SOC --> RET["Return detected PSRAM size (MB)"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/psram/psram.h>`, `<dt-compatible/psram-dt.h>` (or `<dt-compatible/psram-sqpi-dt.h>` for SQPI PSRAM)
- **Kconfig**: `CONFIG_DRIVER_PSRAM`
- **DTS Binding**: `dts/bindings/memory/allwinner,sun252iw1-sqpi-psram.yaml` (`allwinner,sun252iw1-sqpi-psram`, `allwinner,sunxi-psram`)
- **DT Readers**: `dts/include/dt-compatible/psram-dt.h`, `dts/include/dt-compatible/psram-sqpi-dt.h`

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_psram_dt_read_alias(sunxi_psram_t *psram, const char *alias)` | `alias` `[in]`: DTS alias (e.g. `"psram0"`). | `psram` `[out]`: populated parameters and CPU window (`memory_base`, `memory_size`). Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int sunxi_sqpi_psram_dt_read_alias(sunxi_psram_t *psram, const char *alias)` | `alias` `[in]`: DTS alias for SQPI PSRAM controller. | `psram` `[out]`: populated SQPI PSRAM descriptor. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `uint32_t sunxi_psram_init(sunxi_psram_t *psram)` | `psram` `[in,out]`: PSRAM instance with parameters. | Initializes embedded/external PSRAM and stores `psram->size`. Returns detected size in **MB**, or `0` on failure. |
| `uint32_t sunxi_get_psram_size(const sunxi_psram_t *psram)` | `psram` `[in]`: initialized PSRAM instance. | Detected PSRAM size in **MB**. |

## Usage Example

```c
#include <drivers/psram/psram.h>
#include <dt-compatible/psram-dt.h>
#include <log.h>

int board_psram_setup(void)
{
	static sunxi_psram_t psram;

	if (sunxi_psram_dt_read_alias(&psram, "psram0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	uint32_t size_mb = sunxi_psram_init(&psram);
	if (size_mb == 0U) {
		pr_err("PSRAM: init failed\n");
		return -1;
	}
	pr_info("PSRAM: %u MB at 0x%lx\n", size_mb, (unsigned long)psram.memory_base);
	return DRIVER_OK;
}
```
