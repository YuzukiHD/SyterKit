---
title: SoC Identification
description: Lightweight SoC platform ID and die/batch version register reader API
---

`drivers/soc/soc.c` provides a minimal platform identification layer. Paired with the compiled device-tree node `allwinner,soc`, it exposes a unified platform ID to board code and generic drivers.

## Architecture

```mermaid
flowchart LR
    DTS["board.dts: compatible = 'allwinner,soc'"] --> DTR["dts/include/dt-compatible/soc-dt.h"]
    DTR --> DRV["drivers/soc/soc.c"]
    DRV --> API["sunxi_soc_platform_id()"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/soc/soc.h>`, `<dt-compatible/soc-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_SOC`
- **DTS Binding**: `dts/bindings/soc/allwinner,soc.yaml` (`compatible = "allwinner,soc"`)
- **DT Reader**: `dts/include/dt-compatible/soc-dt.h`

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_soc_dt_read_alias(sunxi_soc_t *soc, const char *alias)` | `alias` `[in]`: DTS alias for `allwinner,soc` node. | `soc` `[out]`: register window base/size. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `uint32_t sunxi_soc_platform_id(void)` | None (reads `allwinner,soc` from compiled DT). | Die/batch platform identifier from upper 16 bits of version register, or `0` on error. |

## Usage Example

```c
#include <drivers/soc/soc.h>
#include <log.h>

void print_platform_id(void)
{
	uint32_t id = sunxi_soc_platform_id();
	pr_info("SoC platform ID: 0x%04x\n", id);
}
```
