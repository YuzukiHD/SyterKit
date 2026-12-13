---
title: UFS / SCSI Storage
description: Three-layer Universal Flash Storage (UFS) stack covering UFSHC/UIC link startup, SCSI command set, block I/O API reference, and usage example
---

`drivers/ufs/` provides a bare-metal **UFS (Universal Flash Storage)** storage stack for UFS-equipped SoCs (such as `sun60iw2` / A733). It follows a three-layer architecture: **top-level block device (`ufs.c`)**, **SCSI command layer (`scsi.c`)**, and **UFSHC host controller with UniPro / M-PHY adaptation (`ufshc.c` + `host/sunxi.c`)**.

## Layered Architecture

```mermaid
flowchart TB
    APP["Boot Applications / FatFS / Block I/O"] --> UFS["UFS Block Device Layer (drivers/ufs/ufs.c)<br/>ufs_init() / ufs_read() / ufs_write() / ufs_capacity()"]
    UFS --> SCSI["SCSI Protocol Layer (drivers/ufs/scsi.c)<br/>TEST UNIT READY / REQUEST SENSE / READ(10/16) / WRITE(10/16)"]
    SCSI --> HC["UFSHC Controller Layer (drivers/ufs/ufshc.c)<br/>UTRD / UCD / PRDT / UPIU / UIC DME / Power Mode Switch"]
    HC --> HOST["Platform Host Layer (drivers/ufs/host/)<br/>sun60iw2 M-PHY calibration, refclk, and reset"]
```

## Link Startup & Initialization Flow

```mermaid
flowchart LR
    A["ufshc_init()<br/>HCE reset + M-PHY calibration"] --> B["DME_LINKSTARTUP<br/>Bring up UniPro physical link"]
    B --> C["NOP OUT / Query Descriptor<br/>Probe manufacturer ID & LUN geometry"]
    C --> D["Switch Power Mode<br/>HS-Gear1/2/3/4 lanes"]
    D --> E["ufs_scsi_init()<br/>TEST UNIT READY & READ CAPACITY"]
    E --> F["Ready: ufs_read / ufs_write / ufs_blk_read"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/ufs/ufs.h>`, `<drivers/ufs/scsi.h>`, `<drivers/ufs/ufshc.h>`, `<drivers/ufs/host/sunxi.h>`, `<dt-compatible/ufs-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_UFS`, `CONFIG_DRIVER_UFS_HOST_SUN60IW2`, `CONFIG_DRIVER_UFS_DEBUG`
- **DTS Binding**: `dts/bindings/ufs/allwinner,sunxi-ufs.yaml` (`compatible = "allwinner,sunxi-ufs"`)
- **DT Reader**: `dts/include/dt-compatible/ufs-dt.h`

## Error Codes

Defined in `<drivers/ufs/ufshc.h>`: `UFSHC_ERR_INVALID` (`-1`), `UFSHC_ERR_IO` (`-2`), `UFSHC_ERR_TIMEOUT` (`-3`).

## API Reference

### High-Level Device API (`ufs.h`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_ufs_dt_read_alias(struct ufshc_config *config, const char *alias)` | `alias` `[in]`: e.g. `"ufs0"`. | `config` `[out]`: host base address and timeout. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int ufs_init(struct ufs_device *device, const struct ufshc_config *config)` | `config` `[in]`: host config. | `device` `[out]`: initialized LUN 0 device state. Returns `0` on success, `UFSHC_ERR_*` on error. |
| `int ufs_init_lun(struct ufs_device *device, const struct ufshc_config *config, uint8_t lun)` | `config` `[in]`; `lun` `[in]`: logical unit (`0..UFS_SCSI_MAX_LUN`). | `device` `[out]`: initialized LUN state. Returns `0` on success, `UFSHC_ERR_*` on error. |
| `void ufs_exit(struct ufs_device *device)` | `device` `[in,out]`: UFS device. | None. Stops UFSHCI and clears state. |
| `int ufs_read(struct ufs_device *device, uint64_t lba, uint32_t blocks, void *buffer)` | `device` `[in]`; `lba` `[in]`: starting logical block; `blocks` `[in]`: block count. | `buffer` `[out]`: destination (`blocks * ufs_block_size(device)` bytes). Returns `0` on success, `UFSHC_ERR_*` on error. |
| `int ufs_write(struct ufs_device *device, uint64_t lba, uint32_t blocks, const void *buffer)` | `device` `[in]`; `lba` `[in]`; `blocks` `[in]`; `buffer` `[in]`: source data. | `0` on success, `UFSHC_ERR_*` on error. |
| `uint32_t ufs_blk_read(struct ufs_device *device, void *buffer, uint64_t lba, uint32_t blocks)` / `ufs_blk_write(...)` | MMC-compatible block wrappers. | Number of blocks transferred (`0` on failure). |
| `uint64_t ufs_capacity(const struct ufs_device *device)` / `uint32_t ufs_block_size(...)` / `uint16_t ufs_manufacturer_id(...)` | `device` `[in]`: initialized UFS device. | Addressable block count / block size in bytes (typically 4096) / JEDEC manufacturer ID. |

### SCSI & UFSHCI Low-Level API (`scsi.h`, `ufshc.h`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int ufs_scsi_init(struct ufs_scsi_device *dev, struct ufshc_host *host, uint8_t lun)` | `host` `[in]`, `lun` `[in]`. | `dev` `[out]`: discovered geometry & model. Returns `0` or `UFSHC_ERR_*`. |
| `int ufs_scsi_exec(struct ufs_scsi_device *dev, const uint8_t *cdb, uint8_t cdb_len, void *data, size_t data_len, bool write)` | Custom SCSI CDB and optional data buffer. | `data` `[in,out]`, updates `dev->last_status` and `last_sense`. Returns `0` or `UFSHC_ERR_*`. |
| `int ufs_scsi_test_unit_ready(struct ufs_scsi_device *dev)` / `ufs_scsi_request_sense(...)` | `dev` `[in,out]`. | `0` when ready/succeeded, otherwise `UFSHC_ERR_*`. |
| `int ufshc_init(struct ufshc_host *host, const struct ufshc_config *config)` / `ufshc_exit(...)` | `config` `[in]`. | `host` `[out]`. Returns `0` or `UFSHC_ERR_*`. |
| `int ufshc_dme_get` / `ufshc_dme_set` / `ufshc_dme_get_sel` / `ufshc_dme_set_sel` | `host`, `attribute`, optional `selector`, `peer` (`true` for device). | Reads/writes UniPro DME attribute. Returns `0` or `UFSHC_ERR_*`. |
| `int ufshc_query_flag` / `ufshc_query_attribute` / `ufshc_query_descriptor` / `ufshc_nop` / `ufshc_task_request` | UFS Query UPIU / NOP / Task Management parameters. | Fills output flag/attribute/descriptor buffer. Returns `0` or `UFSHC_ERR_*`. |
| `int ufshc_get_max_power_mode` / `ufshc_change_power_mode` | `host`, `struct ufshc_power_mode *mode`. | Queries or switches UniPro HS/PWM gear and active lanes. Returns `0` or `UFSHC_ERR_*`. |

## Usage Example

```c
#include <drivers/ufs/ufs.h>
#include <dt-compatible/ufs-dt.h>
#include <log.h>
#include <malloc.h>
#include <string.h>

int ufs_read_lba0_demo(void)
{
	struct ufshc_config cfg;
	if (sunxi_ufs_dt_read_alias(&cfg, "ufs0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	/* Place UFS device state and DMA-capable buffer in DRAM */
	struct ufs_device *ufs = malloc(sizeof(*ufs));
	if (!ufs)
		return -1;
	memset(ufs, 0, sizeof(*ufs));

	if (ufs_init(ufs, &cfg) != 0) {
		free(ufs);
		return -1;
	}

	uint32_t blksz = ufs_block_size(ufs);
	pr_info("UFS: mfr=0x%04x, blocks=%llu, blksz=%u\n",
		ufs_manufacturer_id(ufs), (unsigned long long)ufs_capacity(ufs), blksz);

	uint8_t *buf = malloc(blksz);
	if (buf && ufs_read(ufs, 0, 1, buf) == 0)
		pr_info("UFS: LBA0 first word = 0x%08x\n", *(uint32_t *)buf);

	free(buf);
	ufs_exit(ufs);
	free(ufs);
	return DRIVER_OK;
}
```
