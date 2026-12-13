---
title: SID / eFuse
description: Security ID (SID) unique chip ID, bonding/MarkID, thermal calibration, and one-time programmable eFuse API
---

`drivers/sid/` implements the Security ID (SID / eFuse) controller driver with platform offset tables across 18+ SoC variants (`drivers/sid/platform/sid-sun*.c`). It reads unique ChipID words, chip revision / MarkID fields, thermal sensor calibration data, and secure boot OTP regions.

## Architecture

```mermaid
flowchart LR
    APP["Applications (read_chipsid / read_chip_efuse / DRAM calibration)"] --> CORE["drivers/sid/sid.c<br/>sunxi_efuse_read / sram_read / write / dump"]
    CORE --> PLAT["drivers/sid/platform/sid-platform.c<br/>+ per-SoC sid-sun*.c"]
    PLAT --> HW["SID SRAM Mirror (fast read-only) &<br/>SID Control Registers (PRCTL / RDKEY)"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/sid/sid.h>`, `<dt-compatible/sid-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_SID`
- **DTS Binding**: `dts/bindings/soc/allwinner,sunxi-sid.yaml` (`compatible = "allwinner,sunxi-sid"`)
- **DT Reader**: `dts/include/dt-compatible/sid-dt.h`

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_sid_dt_read_alias(sunxi_sid_t *sid, const char *alias)` | `alias` `[in]`: e.g. `"sid0"`. | `sid` `[out]`: SID register base, SRAM mirror base, HV switch reg. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `uint32_t sunxi_efuse_sram_read(const sunxi_sid_t *sid, uint32_t offset)` | `sid` `[in]`: SID instance; `offset` `[in]`: 4-byte aligned offset in eFuse SRAM mirror. | 32-bit mirrored eFuse word, or `0` on invalid instance/offset. |
| `uint32_t sunxi_efuse_read(const sunxi_sid_t *sid, uint32_t offset)` | `sid` `[in]`: SID instance; `offset` `[in]`: eFuse word byte offset. | 32-bit word read directly via SID read key sequence. |
| `int sunxi_efuse_write(const sunxi_sid_t *sid, uint32_t offset, uint32_t value)` | `sid` `[in]`: SID instance; `offset` `[in]`: eFuse byte offset; `value` `[in]`: 32-bit value to burn (**irreversible** OTP). | `0` on success, negative on invalid input or write failure. |
| `void sunxi_efuse_dump(const sunxi_sid_t *sid)` | `sid` `[in]`: SID instance. | None. Dumps the SRAM mirror to console without issuing hardware eFuse read commands. |

## Usage Example

```c
#include <drivers/sid/sid.h>
#include <dt-compatible/sid-dt.h>
#include <log.h>

int sid_read_chipid_demo(void)
{
	sunxi_sid_t sid;
	if (sunxi_sid_dt_read_alias(&sid, "sid0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	uint32_t chipid0 = sunxi_efuse_sram_read(&sid, 0x00);
	uint32_t chipid1 = sunxi_efuse_read(&sid, 0x04);
	pr_info("SID: chipid = %08x %08x\n", chipid0, chipid1);

	sunxi_efuse_dump(&sid);
	return DRIVER_OK;
}
```
