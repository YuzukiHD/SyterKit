---
title: MMC / SD / SDHCI
description: SD/eMMC host controller layered architecture, HS200/HS400 high-speed timing, sampling delay tuning, API reference, and usage example
---

`drivers/mmc/` implements the SD card and eMMC protocol stack together with the SDHCI host controller driver. It supports DMA descriptor transfers, 1/4/8-bit bus widths, DDR50, eMMC **HS200 / HS400** high-speed modes, and automatic sampling-phase delay tuning. Upper layers such as [FatFS](/components/lib/) consume the block device layer directly.

## Layered Architecture

```mermaid
flowchart TB
    FS["Application / FatFS (lib/fatfs/diskio.c)"] --> BLK["Block Device Layer<br/>drivers/mmc/sdcard.c (sdmmc_init / blk_read / blk_write)"]
    BLK --> CORE["SD/MMC Protocol Core<br/>drivers/mmc/core.c (CMD0~CMD55 / OCR / CSD / EXT_CSD)"]
    CORE --> HS["High-Speed Timing<br/>drivers/mmc/hs-timing.c (HS200 / HS400 / fallback)"]
    CORE --> TUNE["Sampling Phase Tuning<br/>drivers/mmc/tuning.c (Sampling Delay Training)"]
    CORE --> SDHCI["SDHCI Host Controller Layer<br/>drivers/mmc/sdhci.c + host/mmc-generic.c"]
```

## Card Enumeration & High-Speed Init Flow

```mermaid
flowchart LR
    A["sunxi_sdhci_init()<br/>Pins, clocks, reset"] --> B["CMD0 reset + CMD8 voltage probe"]
    B --> C["ACMD41 (SD) or CMD1 (eMMC) activation"]
    C --> D["CMD2/CMD3 read CID & assign RCA"]
    D --> E["CMD9 read CSD + CMD7 select card"]
    E --> F["Switch bus width (4/8-bit) & speed mode<br/>(SD HS / eMMC HS200 / HS400)"]
    F --> G["(Optional) CONFIG_DRIVER_MMC_TUNING<br/>Sweep optimal sampling phase window"]
    G --> H["Ready: sdmmc_blk_read / sdmmc_blk_write"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/mmc/sdhci.h>`, `<drivers/mmc/mmc.h>`, `<drivers/mmc/sdcard.h>`, `<drivers/mmc/tuning.h>`, `<dt-compatible/mmc-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_MMC`, optional `CONFIG_DRIVER_MMC_TUNING` (enables high-speed phase tuning), `CONFIG_DRIVER_MMC_SHOW_TRAINING` (prints phase training window)
- **DTS Binding**: `dts/bindings/mmc/allwinner,sunxi-mmc.yaml` (`compatible = "allwinner,sunxi-mmc"`)
- **DT Reader**: `dts/include/dt-compatible/mmc-dt.h`

## Error Codes

Defined in `<drivers/mmc/mmc.h>`: `NO_CARD_ERR` (`-16`), `UNUSABLE_ERR` (`-17`), `COMM_ERR` (`-18`), `TIMEOUT` (`-19`).

## API Reference

### High-Level Card / Block API (`sdcard.h` & `mmc.h`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_sdhci_dt_read_alias(sunxi_sdhci_t *sdhci, const char *alias)` | `alias` `[in]`: DTS alias (e.g. `"mmc0"`, `"mmc2"`). | `sdhci` `[out]`: populated controller, clock, pinctrl, bus width, and card type (`MMC_TYPE_SD` or `MMC_TYPE_EMMC`). Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int sunxi_sdhci_init(sunxi_sdhci_t *sdhci)` | `sdhci` `[in,out]`: populated SDHCI descriptor. | `0` on success, `-1` on failure. Enables clocks/pins, sets I/O voltage, and initializes host capabilities. |
| `int sdmmc_init(sdmmc_pdata_t *data, sunxi_sdhci_t *hci)` | `hci` `[in]`: initialized `sunxi_sdhci_t *`. | `data` `[out]`: binds `data->hci = hci`, probes SD/eMMC card, sets `data->online`. Returns `0` on success, `-1` on failure. |
| `uint32_t sdmmc_blk_read(sdmmc_pdata_t *data, uint8_t *buf, uint32_t blkno, uint32_t blkcnt)` | `data` `[in]`: initialized card; `blkno` `[in]`: start 512-byte sector; `blkcnt` `[in]`: sector count. | `buf` `[out]`: read data (`blkcnt * 512` bytes). Returns number of blocks read (`blkcnt` on success, `0` on failure). |
| `uint32_t sdmmc_blk_write(sdmmc_pdata_t *data, uint8_t *buf, uint32_t blkno, uint32_t blkcnt)` | `data` `[in]`: initialized card; `buf` `[in]`: source buffer; `blkno` `[in]`: start sector; `blkcnt` `[in]`: sector count. | Returns number of blocks written (`blkcnt` on success, `0` on failure). |
| `int sunxi_mmc_init(void *sdhci_hdl)` | `sdhci_hdl` `[in,out]`: `sunxi_sdhci_t *`. | `0` on success, negative (`NO_CARD_ERR` / `UNUSABLE_ERR` / `TIMEOUT`) on failure. |
| `uint32_t sunxi_mmc_blk_read(void *sdhci, void *dst, uint32_t start, uint32_t blkcnt)` | Lower-level block read directly on `sunxi_sdhci_t *`. | `dst` `[out]`: read bytes. Returns blocks read (`0` on failure). |
| `uint32_t sunxi_mmc_blk_write(void *sdhci, void *dst, uint32_t start, uint32_t blkcnt)` | Lower-level block write directly on `sunxi_sdhci_t *` (`dst` is source buffer). | Returns blocks written (`0` on failure). |

### Low-Level SDHCI & Tuning API (`sdhci.h` & `tuning.h`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_sdhci_core_init(sunxi_sdhci_t *sdhci)` | `sdhci` `[in,out]`: host controller. | `0` on success, `-1` on failure. Resets controller core and eMMC reset pin. |
| `void sunxi_sdhci_set_ios(sunxi_sdhci_t *sdhci)` | `sdhci` `[in]`: applies `sdhci->mmc.clock`, `bus_width`, `speed_mode`. | None. |
| `int sunxi_sdhci_xfer(sunxi_sdhci_t *sdhci, mmc_cmd_t *cmd, mmc_data_t *data)` | `sdhci` `[in]`; `cmd` `[in,out]`: command opcode/arg (response written to `cmd->response`); `data` `[in,out]`: optional data transfer (`NULL` for command-only). | `0` on success, `-1` on error. |
| `int sunxi_sdhci_xfer_timeout(sunxi_sdhci_t *sdhci, mmc_cmd_t *cmd, mmc_data_t *data, uint32_t timeout_us)` | Same as `sunxi_sdhci_xfer`, with custom polling timeout in microseconds. | `0` on success, `-1` on timeout/error. |
| `int sunxi_sdhci_set_mclk(sunxi_sdhci_t *sdhci, uint32_t clk_hz)` / `uint32_t sunxi_sdhci_get_mclk(sunxi_sdhci_t *sdhci)` | `clk_hz` `[in]`: desired module clock in Hz. | `0` / `-1` for setter; current Hz for getter. |
| `int sunxi_sdhci_update_phase(sunxi_sdhci_t *sdhci)` / `sunxi_sdhci_set_io_voltage(...)` / `sunxi_sdhci_set_skew(...)` | Host timing & I/O rail hooks. | `0` on success, negative on error. |
| `void sunxi_sdhci_dump_reg(sunxi_sdhci_t *sdhci)` | `sdhci` `[in]`: host controller. | None. Prints register dump for diagnostics. |
| `sunxi_mmc_execute_tuning` / `sunxi_mmc_execute_hs400_command_tuning` / `sunxi_mmc_execute_hs400_tuning` / `sunxi_mmc_tuning_reset` | `sdhci` `[in,out]`: host with `CONFIG_DRIVER_MMC_TUNING=y`. | `0` on success, negative if no valid sample window found. |

## Usage Example

```c
#include <drivers/mmc/sdcard.h>
#include <dt-compatible/mmc-dt.h>
#include <log.h>

int mmc_read_mbr_demo(void)
{
	static sunxi_sdhci_t sdhci0;
	static sdmmc_pdata_t card0;
	static uint8_t sector[512] __attribute__((aligned(64)));

	if (sunxi_sdhci_dt_read_alias(&sdhci0, "mmc0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	if (sunxi_sdhci_init(&sdhci0) != 0)
		return -1;
	if (sdmmc_init(&card0, &sdhci0) != 0)
		return -1;

	/* Read sector 0 (MBR) */
	if (sdmmc_blk_read(&card0, sector, 0, 1) != 1) {
		pr_err("MMC: read sector 0 failed\n");
		return -1;
	}
	pr_info("MMC: MBR signature = %02x %02x\n", sector[510], sector[511]);
	return DRIVER_OK;
}
```
