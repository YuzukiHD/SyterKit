---
title: SPI Bus Controller
description: General-purpose SPI master controller with single/dual/quad I/O, chip-select management, dynamic clock scaling, and optional DMA RX
---

`drivers/spi/spi.c` implements the general-purpose SPI master controller driver supporting single, dual, and quad I/O modes, hardware/software chip-select control, and optional DMA receive channels. It serves as the underlying bus transport for `spi-nor`, `spi-nand`, and `spi_lcd`.

## SPI Transfer Flow

```mermaid
flowchart LR
    DT["spi-dt.h loads sunxi_spi_t<br/>allwinner,sunxi-spi"] --> INIT["sunxi_spi_init(&spi)<br/>Pin mux / clock reset / FIFO init"]
    INIT --> CLK["(Optional) sunxi_spi_update_clk(&spi, hz)"]
    CLK --> CS["sunxi_spi_select(&spi, cs)<br/>Select chip-select line"]
    CS --> XFER["sunxi_spi_transfer(&spi, mode, tx, txlen, rx, rxlen)<br/>Single / Dual / Quad transfer"]
    XFER --> DIS["sunxi_spi_disable(&spi)"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/spi/spi.h>`, `<dt-compatible/spi-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_SPI`
- **DTS Binding**: `dts/bindings/spi/allwinner,sunxi-spi.yaml` (`compatible = "allwinner,sunxi-spi"`)
- **DT Reader**: `dts/include/dt-compatible/spi-dt.h`

## Key Types

- `spi_io_mode_t`: `SPI_IO_SINGLE`, `SPI_IO_DUAL_RX`, `SPI_IO_QUAD_RX`, `SPI_IO_QUAD_IO`.
- `spi_speed_mode_t`: `SPI_LOW_FREQUENCY` (24 MHz), `SPI_MOD_FREQUENCY` (50 MHz), `SPI_HIGH_FREQUENCY` (60 MHz), `SPI_MAX_FREQUENCY` (100 MHz).
- `sunxi_spi_t`: base address, controller ID, clock settings, GPIO muxes (CS/SCK/MISO/MOSI/WP/HOLD), optional `dma_handle`.

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_spi_dt_read_alias(sunxi_spi_t *spi, const char *alias, sunxi_dma_t *dma)` | `alias` `[in]`: e.g. `"spi0"`; `dma` `[in]`: initialized `sunxi_dma_t *` matching DTS `dmas`, or `NULL` if PIO-only. | `spi` `[out]`: populated SPI config. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int sunxi_spi_init(sunxi_spi_t *spi)` | `spi` `[in,out]`: SPI instance. | `0` on success, negative on error. Sets up GPIO, clocks, FIFO, and DMA RX channel if attached. |
| `void sunxi_spi_disable(sunxi_spi_t *spi)` | `spi` `[in,out]`: SPI instance. | None. Disables SPI bus, releases DMA channel (if used), gates clock. |
| `int sunxi_spi_update_clk(sunxi_spi_t *spi, uint32_t clk)` | `spi` `[in,out]`: SPI instance; `clk` `[in]`: new bus clock in Hz. | `0` on success, negative on error. |
| `int sunxi_spi_select(sunxi_spi_t *spi, uint8_t chip_select)` | `spi` `[in,out]`: SPI instance; `chip_select` `[in]`: hardware CS line index. | `0` on success, negative on error. |
| `int sunxi_spi_transfer(sunxi_spi_t *spi, spi_io_mode_t mode, void *txbuf, uint32_t txlen, void *rxbuf, uint32_t rxlen)` | `spi` `[in]`: instance; `mode` `[in]`: single/dual/quad mode; `txbuf` `[in]`: TX bytes (or `NULL`); `txlen` `[in]`: TX byte count; `rxlen` `[in]`: RX byte count. | `rxbuf` `[out]`: received bytes (when `rxlen > 0`). Returns total bytes transferred (`txlen + rxlen`), or negative on error. |

## Usage Example

```c
#include <drivers/spi/spi.h>
#include <dt-compatible/spi-dt.h>
#include <log.h>

int spi_jedec_id_demo(void)
{
	static sunxi_spi_t spi0;
	uint8_t tx[1] = { 0x9f }; /* JEDEC RDID */
	uint8_t rx[3] = { 0 };

	if (sunxi_spi_dt_read_alias(&spi0, "spi0", NULL) != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	if (sunxi_spi_init(&spi0) != 0)
		return -1;

	sunxi_spi_select(&spi0, 0);
	sunxi_spi_update_clk(&spi0, SPI_LOW_FREQUENCY);

	int xfer = sunxi_spi_transfer(&spi0, SPI_IO_SINGLE, tx, sizeof(tx), rx, sizeof(rx));
	if (xfer < 0)
		return -1;

	pr_info("SPI JEDEC ID: %02x %02x %02x\n", rx[0], rx[1], rx[2]);
	sunxi_spi_disable(&spi0);
	return DRIVER_OK;
}
```
