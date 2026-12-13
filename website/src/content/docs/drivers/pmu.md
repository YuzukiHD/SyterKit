---
title: PMU (AXP Series)
description: X-Powers AXP1530 / AXP2101 / AXP2202 / AXP333 / AXP8191 PMIC driver architecture, stepped voltage tables, API reference, and usage example
---

`drivers/pmu/` supports five X-Powers AXP power management ICs (PMICs): **AXP1530**, **AXP2101**, **AXP2202**, **AXP333**, and **AXP8191**. Following SyterKit's [explicit driver model](/architecture/driver-model/), PMUs are bound in application code rather than matched via a DTS compatible string. The application initializes the underlying [I2C bus](/drivers/i2c/), binds a chip-specific `axp_pmu_t` instance, initializes the PMIC, and programs DCDC / LDO voltage rails by name before DRAM initialization.

## Architecture

```mermaid
flowchart TB
    APP["Application (main.c)<br/>Selects board PMIC model explicitly"] --> CHIP["Chip-Specific Driver (DEFINE_AXP_PMU)"]
    CHIP --> C1["axp1530.c (supports dual-phase mode)"]
    CHIP --> C2["axp2101.c"]
    CHIP --> C3["axp2202.c"]
    CHIP --> C4["axp333.c"]
    CHIP --> C5["axp8191.c"]
    C1 & C2 & C3 & C4 & C5 --> CORE["Generic Stepped Voltage Engine<br/>drivers/pmu/axp.c (axp_set_vol / axp_get_vol)"]
    CORE --> I2C["drivers/i2c (sunxi_i2c_read / write)"]
```

## Voltage Control Flow

```mermaid
flowchart LR
    A["sunxi_i2c_init(&i2c)"] --> B["pmu_axpXXXX_config(&pmu, &i2c)<br/>Bind I2C bus and chip address"]
    B --> C["pmu_axpXXXX_init(&pmu)<br/>Verify Chip ID and apply defaults"]
    C --> D["pmu_axpXXXX_set_vol(&pmu, 'dcdc1', 1100, 1)<br/>Look up stepped table and enable rail"]
    D --> E["pmu_axpXXXX_get_vol(&pmu, 'dcdc1')<br/>Read back active voltage (mV)"]
```

## Headers & Kconfig

- **Header**: `<drivers/pmu/axp.h>`
- **Kconfig**: `CONFIG_DRIVER_PMIC_AXP` (enables the generic AXP engine and chip-specific options)
- **DTS Binding**: None. Bind the PMU explicitly to an initialized `sunxi_i2c_t` controller in board/application code.

Supported chip families (`DEFINE_AXP_PMU(<chip>)`): `axp1530`, `axp2101`, `axp2202`, `axp333`, `axp8191`.

## API Reference

Replace `<chip>` with one of `axp1530`, `axp2101`, `axp2202`, `axp333`, `axp8191`:

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int pmu_<chip>_config(axp_pmu_t *pmu, sunxi_i2c_t *i2c)` | `i2c` `[in]`: I2C controller descriptor bound to the PMIC bus. | `pmu` `[out]`: configured PMU handle with chip type & I2C address(es). Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int pmu_<chip>_init(axp_pmu_t *pmu)` | `pmu` `[in,out]`: configured PMU handle (I2C bus must be initialized first). | `0` on success (probes chip ID via I2C and initializes PMIC); negative if chip is unreachable or ID mismatches. |
| `int pmu_<chip>_set_vol(axp_pmu_t *pmu, char *name, int set_vol, int onoff)` | `pmu` `[in]`: initialized PMU; `name` `[in]`: rail name (e.g. `"dcdc1"`, `"dcdc2"`, `"aldo1"`, `"bldo1"`); `set_vol` `[in]`: target voltage in **mV** (pass `0` to keep voltage unchanged); `onoff` `[in]`: `1` to enable rail, `0` to disable, `-1` to leave state unchanged. | `0` on success; negative if rail name is unknown, out of range, or I2C transfer fails. |
| `int pmu_<chip>_get_vol(axp_pmu_t *pmu, char *name)` | `pmu` `[in]`: initialized PMU; `name` `[in]`: rail name. | Current rail voltage in **mV** (non-negative), or negative on error. |
| `void pmu_<chip>_dump(axp_pmu_t *pmu)` | `pmu` `[in]`: initialized PMU. | None. Logs all rail voltages and enable states via `printk`. |
| `int pmu_axp1530_set_dual_phase(axp_pmu_t *pmu)` | `pmu` `[in]`: initialized AXP1530 handle. | `0` on success, `-1` on error. Enables dual-phase DCDC mode on AXP1530. |
| `int axp_set_vol(axp_pmu_t *pmu, char *name, int set_vol, int onoff, axp_contrl_info *tbl, uint8_t tbl_size)` | Generic table-driven rail setter used internally by each PMIC driver. | `0` on success, negative on error. |
| `int axp_get_vol(axp_pmu_t *pmu, char *name, axp_contrl_info *tbl, uint8_t tbl_size)` | Generic table-driven rail reader. | Voltage in mV, or negative on error. |
| `bool axp_pmu_matches(const axp_pmu_t *pmu, axp_pmu_type_t type)` | `pmu` `[in]`: PMU handle; `type` `[in]`: expected `axp_pmu_type_t` enum value. | `true` if `pmu` is configured with a valid I2C bus/address and matches `type`; `false` otherwise. |

## Usage Example

```c
#include <drivers/i2c/i2c.h>
#include <drivers/pmu/axp.h>
#include <dt-compatible/i2c-dt.h>
#include <log.h>

int board_pmu_setup(axp_pmu_t *pmu)
{
	static sunxi_i2c_t r_i2c0;

	if (sunxi_i2c_dt_read_alias(&r_i2c0, "r_i2c0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	if (pmu_axp2202_config(pmu, &r_i2c0) != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	sunxi_i2c_init(&r_i2c0);
	if (pmu_axp2202_init(pmu) != 0) {
		pr_err("PMU: AXP2202 init failed\n");
		return -1;
	}

	/* Set dcdc1 to 1100 mV and enable it */
	if (pmu_axp2202_set_vol(pmu, "dcdc1", 1100, 1) != 0)
		return -1;

	int mv = pmu_axp2202_get_vol(pmu, "dcdc1");
	pr_info("PMU: dcdc1 = %d mV\n", mv);
	pmu_axp2202_dump(pmu);
	return DRIVER_OK;
}
```
