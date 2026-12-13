---
title: RTC & Boot Mode
description: Always-on RTC general-purpose scratch registers (GPR), FEL reboot flag, DRAM parameter handoff, and boot mode API
---

`drivers/rtc/rtc.c` wraps the battery-backed / always-on RTC **General Purpose Registers (GPR)** that retain state across warm resets. Firmware uses these scratch slots to request USB FEL recovery mode on the next reboot, record boot timestamps, and pass boot modes or DRAM parameter addresses between boot stages.

## Typical GPR Uses

```mermaid
flowchart LR
    GPR["RTC General Purpose Registers"] --> FEL["rtc_set_fel_flag() / probe / clear<br/>Enter BROM USB FEL on warm reset"]
    GPR --> BOOT["rtc_set_bootmode_flag() / get<br/>Pass Recovery / Fastboot / Normal mode"]
    GPR --> TIME["rtc_set_start_time_ms()<br/>Record boot timing baseline"]
    GPR --> DRAM["rtc_set_dram_para()<br/>Store DRAM parameter physical address for later stages"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/rtc/rtc.h>`, `<dt-compatible/rtc-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_RTC`
- **DTS Binding**: `dts/bindings/rtc/allwinner,sunxi-rtc.yaml` (`compatible = "allwinner,sunxi-rtc"`)
- **DT Reader**: `dts/include/dt-compatible/rtc-dt.h`

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_rtc_dt_read_alias(sunxi_rtc_t *rtc, const char *alias)` | `alias` `[in]`: e.g. `"rtc0"`. | `rtc` `[out]`: populated scratch register base/size. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `void rtc_write_data(const sunxi_rtc_t *rtc, int index, uint32_t val)` | `rtc` `[in]`: RTC instance; `index` `[in]`: 32-bit register slot index; `val` `[in]`: value to store. | None. |
| `uint32_t rtc_read_data(const sunxi_rtc_t *rtc, int index)` | `rtc` `[in]`: RTC instance; `index` `[in]`: slot index. | 32-bit register value (`0` if invalid). |
| `void rtc_set_fel_flag(const sunxi_rtc_t *rtc)` | `rtc` `[in]`: RTC instance. | None. Writes `EFEX_FLAG` (`0x5AA5A55A`) into slot `RTC_FEL_INDEX` (`2`). |
| `uint32_t rtc_probe_fel_flag(const sunxi_rtc_t *rtc)` | `rtc` `[in]`: RTC instance. | `1` if `EFEX_FLAG` is set, `0` otherwise. |
| `void rtc_clear_fel_flag(const sunxi_rtc_t *rtc)` | `rtc` `[in]`: RTC instance. | None. Clears slot `RTC_FEL_INDEX`. |
| `void rtc_set_start_time_ms(const sunxi_rtc_t *rtc)` | `rtc` `[in]`: RTC instance. | None. Saves current millisecond uptime in RTC scratch register. |
| `void rtc_set_dram_para(const sunxi_rtc_t *rtc, uint32_t dram_para_addr)` | `rtc` `[in]`: RTC instance; `dram_para_addr` `[in]`: physical address of DRAM parameters. | None. Writes and verifies slot `RTC_DRAM_PARA_ADDR` (`3`). |
| `int rtc_set_bootmode_flag(const sunxi_rtc_t *rtc, uint8_t flag)` | `rtc` `[in]`: RTC instance; `flag` `[in]`: boot mode byte. | `0` on success, negative on error. |
| `int rtc_get_bootmode_flag(const sunxi_rtc_t *rtc)` | `rtc` `[in]`: RTC instance. | Stored boot mode byte (or negative on error). |

## Usage Example

```c
#include <drivers/rtc/rtc.h>
#include <dt-compatible/rtc-dt.h>
#include <log.h>

int rtc_bootflag_demo(void)
{
	sunxi_rtc_t rtc;
	if (sunxi_rtc_dt_read_alias(&rtc, "rtc0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	if (rtc_probe_fel_flag(&rtc)) {
		pr_info("RTC: FEL flag detected, clearing before next boot\n");
		rtc_clear_fel_flag(&rtc);
	}

	rtc_set_bootmode_flag(&rtc, 0x01);
	int mode = rtc_get_bootmode_flag(&rtc);
	pr_info("RTC: bootmode=0x%02x, custom[0]=0x%08x\n", mode, rtc_read_data(&rtc, 0));
	return DRIVER_OK;
}
```
