---
title: SPIF Flash Controller
description: High-speed SPI Flash Controller (SPIF v0/v1/v2) architecture, spi_mem_op transaction model, DTR, and XIP memory mapping API
---

`drivers/spif/` implements the dedicated high-speed SPI Flash Controller (SPIF) across hardware revisions V0, V1, and V2. Compared to general-purpose SPI, SPIF natively supports structured `spi_mem_op` transactions (command/address/mode/dummy/data), DMA descriptor transfers, DTR (double transfer rate) sampling, sampling delay calibration, 1-1-4 / 1-4-4 / 4-4-4 command modes, and read-only XIP memory mapping (`SUNXI_SPIF_XIP_BASE` = `0x0e000000`, up to `32 MiB`).

## Architecture & `spi_mem_op` Transaction Model

```mermaid
flowchart TB
    MTD["drivers/mtd/spif-nor/spif-nor.c"] --> CORE["drivers/spif/spif-sunxi.c<br/>sunxi_spif_exec_op(spif, &op)"]
    CORE --> OP["struct spi_mem_op<br/>cmd (opcode/buswidth) + addr (val/nbytes) + dummy + data (dir/buf/nbytes)"]
    CORE --> VER["Hardware Revision Adaptation<br/>SPIF_V0 / SPIF_V1 / SPIF_V2"]
    CORE --> XIP["XIP Mode<br/>sunxi_spif_xip_enable / disable"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/spif/spif.h>`, `<dt-compatible/spif-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_SPIF`, `CONFIG_DRIVER_SPIF_V0` / `CONFIG_DRIVER_SPIF_V1` / `CONFIG_DRIVER_SPIF_V2`
- **DTS Binding**: `dts/bindings/spif/allwinner,sunxi-spif.yaml` (`compatible = "allwinner,sunxi-spif"`)
- **DT Reader**: `dts/include/dt-compatible/spif-dt.h`

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_spif_dt_read_alias(sunxi_spif_t *spif, const char *alias)` | `alias` `[in]`: e.g. `"spif0"`. | `spif` `[out]`: populated SPIF controller config. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int sunxi_spif_init(sunxi_spif_t *spif)` | `spif` `[in,out]`: SPIF instance. | `0` on success, negative on error. |
| `void sunxi_spif_disable(sunxi_spif_t *spif)` | `spif` `[in,out]`: SPIF instance. | None. Disables controller and clocks. |
| `int sunxi_spif_select(sunxi_spif_t *spif, uint8_t chip_select)` | `spif` `[in,out]`: instance; `chip_select` `[in]`: CS line index. | `0` on success, negative on error. |
| `int sunxi_spif_update_clk(sunxi_spif_t *spif, uint32_t speed_hz)` | `spif` `[in,out]`: instance; `speed_hz` `[in]`: target clock (`187500..150000000` Hz). | `0` on success (updates `spif->actual_speed_hz`), negative on error. |
| `int sunxi_spif_set_config(sunxi_spif_t *spif, const struct spif_cfg *cfg)` | `spif` `[in,out]`: instance; `cfg` `[in]`: bitmask `valid` (`SPIF_CFG_*`) selecting speed, DTR, sample mode, sample delay. | `0` on success, negative on error. |
| `int sunxi_spif_exec_op(sunxi_spif_t *spif, const struct spi_mem_op *op)` | `spif` `[in]`: instance; `op` `[in]`: command/addr/dummy/data descriptor (`SPI_MEM_NO_DATA`, `SPI_MEM_DATA_IN`, `SPI_MEM_DATA_OUT`). | Reads into `op->data.buf.in` when `dir == SPI_MEM_DATA_IN`. Returns `0` on success, negative on error. |
| `int sunxi_spif_xip_enable(sunxi_spif_t *spif, const struct spi_mem_op *op, uint32_t len)` | `spif` `[in]`: instance; `op` `[in]`: read command template (`op->addr.val` is base flash offset); `len` `[in]`: window size (`<= SUNXI_SPIF_XIP_SIZE`). | Maps flash read-only at `SUNXI_SPIF_XIP_BASE`. Returns `0` on success, negative on error. Do not issue other ops while XIP is active. |
| `int sunxi_spif_xip_disable(sunxi_spif_t *spif)` | `spif` `[in]`: instance. | `0` on success, negative on error. |

## Usage Example

```c
#include <drivers/spif/spif.h>
#include <dt-compatible/spif-dt.h>
#include <log.h>

int spif_read_id_demo(void)
{
	static sunxi_spif_t spif;
	uint8_t id[3] = { 0 };

	if (sunxi_spif_dt_read_alias(&spif, "spif0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	if (sunxi_spif_init(&spif) != 0)
		return -1;

	struct spi_mem_op op = {
		.cmd  = { .nbytes = 1, .buswidth = SPI_MEM_BUSWIDTH_1, .opcode = 0x9f },
		.data = {
			.buswidth = SPI_MEM_BUSWIDTH_1,
			.dir      = SPI_MEM_DATA_IN,
			.nbytes   = sizeof(id),
			.buf.in   = id,
		},
	};
	if (sunxi_spif_exec_op(&spif, &op) != 0)
		return -1;

	pr_info("SPIF flash ID: %02x %02x %02x\n", id[0], id[1], id[2]);
	return DRIVER_OK;
}
```
