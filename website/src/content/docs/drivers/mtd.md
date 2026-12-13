---
title: MTD Flash (SPI-NOR / SPIF-NOR / SPI-NAND)
description: Serial flash storage abstraction supporting JEDEC SFDP probing, 4-byte addressing, SPIF XIP execution, and SPI-NAND ECC/OOB reads
---

`drivers/mtd/` provides three serial flash drivers exposing byte- and block-level read, write, and erase interfaces on top of the generic [SPI controller](/drivers/spi/) (`drivers/spi`) or the dedicated [SPIF controller](/drivers/spif/) (`drivers/spif`).

## Subsystem Architecture

```mermaid
flowchart TB
    APP["Boot Applications (syter_boot_spi / syter_boot_sdnand)"] --> NOR["SPI-NOR (spi-nor.c)<br/>compatible: jedec,spi-nor<br/>JEDEC SFDP dynamic discovery"]
    APP --> SNOR["SPIF-NOR (spif-nor.c)<br/>compatible: jedec,spi-nor<br/>Hardware XIP memory mapping"]
    APP --> NAND["SPI-NAND (spi-nand.c)<br/>compatible: spi-nand<br/>Page cache, on-die ECC, OOB"]

    NOR --> SPI["drivers/spi (Generic SPI Controller)"]
    NAND --> SPI
    SNOR --> SPIF["drivers/spif (Dedicated High-Speed SPIF Controller)"]
```

## Headers, Kconfig & DTS Binding

- **Headers**:
  - SPI NOR: `<drivers/mtd/spi-nor.h>`, `<dt-compatible/spi-nor-dt.h>`
  - SPI NAND: `<drivers/mtd/spi-nand.h>`, `<dt-compatible/spi-nand-dt.h>`
  - SPIF NOR: `<drivers/mtd/spif-nor.h>`, `<dt-compatible/spif-nor-dt.h>`
- **DTS Compatibles**: `jedec,spi-nor` (SPI NOR and SPIF NOR), `spi-nand` (SPI NAND)

| Kconfig Option | Description |
| --- | --- |
| `CONFIG_DRIVER_MTD` | Enable the MTD serial flash subsystem |
| `CONFIG_DRIVER_MTD_SPI_NOR` | Enable SPI-NOR flash driver over generic SPI |
| `CONFIG_DRIVER_MTD_SPIF_NOR` | Enable SPIF-NOR flash driver (with XIP) over SPIF |
| `CONFIG_DRIVER_MTD_SPI_NAND` | Enable SPI-NAND flash driver |

## API Reference

### SPI NOR (`spi_nor_t`, over `sunxi_spi_t`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int spi_nor_dt_read_alias(spi_nor_t *nor, const char *alias, sunxi_spi_t *spi)` | `alias` `[in]`: e.g. `"spinor0"`; `spi` `[in]`: parent `sunxi_spi_t *`. | `nor` `[out]`: chip-select & frequency settings. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int spi_nor_detect(spi_nor_t *nor)` | `nor` `[in,out]`: bound to initialized `sunxi_spi_t`. | Populates `nor->info` (ID, capacity, opcodes, SFDP). Returns `0` on success, `-1` if no flash detected. |
| `uint32_t spi_nor_read(spi_nor_t *nor, uint8_t *buf, uint32_t addr, uint32_t rxlen)` | `nor` `[in]`; `addr` `[in]`: byte offset; `rxlen` `[in]`: byte count. | `buf` `[out]`: read data. Returns bytes actually read. |
| `uint32_t spi_nor_read_block(spi_nor_t *nor, uint8_t *buf, uint32_t blk_no, uint32_t blk_cnt)` | `nor` `[in]`; `blk_no` `[in]`: starting block; `blk_cnt` `[in]`: block count (`nor->info.blksz`). | `buf` `[out]`: read blocks. Returns blocks read. |
| `uint32_t spi_nor_write(spi_nor_t *nor, const uint8_t *buf, uint32_t addr, uint32_t txlen)` | `nor` `[in]`; `buf` `[in]`: source bytes; `addr` `[in]`: destination byte offset (must be erased); `txlen` `[in]`: length. | Returns bytes programmed, or `0` on failure. |

### SPI NAND (`spi_nand_t`, over `sunxi_spi_t`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int spi_nand_dt_read_alias(spi_nand_t *nand, const char *alias, sunxi_spi_t *spi)` | `alias` `[in]`: e.g. `"spinand0"`; `spi` `[in]`: parent `sunxi_spi_t *`. | `nand` `[out]`: chip-select & frequency. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int spi_nand_detect(spi_nand_t *nand)` | `nand` `[in,out]`: bound to initialized `sunxi_spi_t`. | Populates `nand->info` (page/spare/block geometry, IO mode). Returns `0` on success, `-1` on failure. |
| `uint32_t spi_nand_read(spi_nand_t *nand, uint8_t *buf, uint32_t addr, uint32_t rxlen)` | `nand` `[in]`; `addr` `[in]`: byte offset; `rxlen` `[in]`: bytes to read. | `buf` `[out]`: read data. Returns bytes read. |
| `uint32_t spi_nand_write(spi_nand_t *nand, const uint8_t *buf, uint32_t addr, uint32_t txlen)` | `nand` `[in]`; `buf` `[in]`: source bytes; `addr` `[in]`: byte offset (blocks must be erased; caller handles bad blocks); `txlen` `[in]`: length. | Returns bytes programmed, or `0` on failure. |

### SPIF NOR (`spif_nor_t`, over `sunxi_spif_t`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int spif_nor_dt_read_alias(spif_nor_t *nor, const char *alias, sunxi_spif_t *spif)` | `alias` `[in]`; `spif` `[in]`: parent `sunxi_spif_t *`. | `nor` `[out]`: populated flash descriptor. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int spif_nor_detect(spif_nor_t *nor)` | `nor` `[in,out]`: optional `params_offset` (64 KiB-aligned training area) and `clear_block_protect`. | Populates `nor->info`, runs optional sampling training. Returns `0` on success, `DRIVER_ERROR_INVALID` on failure. |
| `uint32_t spif_nor_read(spif_nor_t *nor, uint8_t *buf, uint32_t addr, uint32_t rxlen)` | `nor` `[in]`; `addr` `[in]`; `rxlen` `[in]`. | `buf` `[out]`. Returns bytes read. |
| `uint32_t spif_nor_read_block(spif_nor_t *nor, uint8_t *buf, uint32_t blk_no, uint32_t blk_cnt)` | `nor` `[in]`; `blk_no` `[in]`; `blk_cnt` `[in]`. | `buf` `[out]`. Returns blocks read. |
| `int spif_nor_erase(spif_nor_t *nor, uint32_t addr, uint32_t len)` | `nor` `[in]`; `addr` `[in]`, `len` `[in]`: multiples of erase block size (64 KiB / 32 KiB / 4 KiB). | `0` on success, negative on error. |
| `uint32_t spif_nor_write(spif_nor_t *nor, const uint8_t *buf, uint32_t addr, uint32_t txlen)` | `nor` `[in]`; `buf` `[in]`; `addr` `[in]` (erased); `txlen` `[in]`. | Returns bytes programmed, or `0` on failure. |
| `int spif_nor_xip_enable(spif_nor_t *nor, uint32_t offset, uint32_t len)` / `int spif_nor_xip_disable(spif_nor_t *nor)` | `offset` `[in]`: flash start offset; `len` `[in]`: mapped window length (`<= 32 MiB`). | Maps/unmaps flash at `SUNXI_SPIF_XIP_BASE`. Returns `0` on success, negative on error. |

## Usage Example (SPIF NOR Read + XIP)

```c
#include <drivers/mtd/spif-nor.h>
#include <dt-compatible/spif-dt.h>
#include <dt-compatible/spif-nor-dt.h>
#include <log.h>

int spif_nor_demo(void)
{
	static sunxi_spif_t spif0;
	static spif_nor_t nor;
	uint8_t buf[256];

	if (sunxi_spif_dt_read_alias(&spif0, "spif0") != DRIVER_OK ||
	    spif_nor_dt_read_alias(&nor, "spinor0", &spif0) != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	if (sunxi_spif_init(&spif0) != 0 || spif_nor_detect(&nor) != 0)
		return -1;

	pr_info("SPIF NOR: %s, %u bytes\n", nor.info.name, nor.info.capacity);
	uint32_t n = spif_nor_read(&nor, buf, 0x0, sizeof(buf));
	pr_info("Read %u bytes, first word=0x%08x\n", n, *(uint32_t *)buf);

	/* Map first 4 MiB for direct XIP reads at SUNXI_SPIF_XIP_BASE */
	if (spif_nor_xip_enable(&nor, 0, 4U * 1024U * 1024U) == 0) {
		uint32_t xip_word = *(const volatile uint32_t *)SUNXI_SPIF_XIP_BASE;
		pr_info("XIP first word=0x%08x\n", xip_word);
		spif_nor_xip_disable(&nor);
	}
	return DRIVER_OK;
}
```
