---
title: Driver Model
description: Three-layer static driver model without a runtime registry, explicit initialization, and SoC ops tables
---

SyterKit avoids runtime driver and device-bus registries (`drivers/core.c` has been removed). Instead, it uses a **three-layer static composition model** so the entire call graph stays visible to the compiler for constant folding and to the linker for `--gc-sections` dead-code elimination.

## Three-Layer Driver Architecture

```mermaid
flowchart TB
    subgraph Layer3["Layer 3: Application Composition (boards/&lt;board&gt;/&lt;app&gt;/main.c)"]
        M["Statically allocate device structs<br/>Control init order and error handling"]
    end

    subgraph Layer2["Layer 2: Peripheral Drivers (drivers/&lt;subsys&gt;/)"]
        Common["Common protocol & control logic<br/>(e.g., remoteproc.c / dram.c / serial.c)"]
        Ops["SoC-specific ops table<br/>(Single implementation linked via Kconfig)"]
    end

    subgraph Layer1["Layer 1: Compile-Time DT Readers (dts/include/dt-compatible/)"]
        Reader["always_inline readers<br/>Extract pins, clocks, and offsets from DT"]
    end

    M -->|"1. Populate config structs"| Reader
    Reader -->|"2. Compile-time constant folding"| M
    M -->|"3. Explicitly call driver APIs"| Common
    Common -->|"4. Dispatch SoC register ops"| Ops
```

## Common Return Status Codes (`include/driver.h`)

All drivers share a unified return-code convention:

| Macro | Value | Meaning |
| --- | --- | --- |
| `DRIVER_OK` | `0` | Operation succeeded |
| `DRIVER_ERROR_INVALID` | `-1` | Invalid argument, missing DT node, or hardware init failure |
| `DRIVER_ERROR_EXISTS` | `-2` | Target resource or instance already exists |

## Explicit Initialization Pattern

Each application declares static device instances in `main()` and calls their initialization routines directly:

```c
#include <driver.h>
#include <dt-compatible/serial-dt.h>
#include <dt-compatible/i2c-dt.h>
#include <dt-compatible/dram-dt.h>
#include <drivers/clk/clk.h>
#include <drivers/pmu/axp.h>

int main(void)
{
    static sunxi_serial_t uart;
    static sunxi_i2c_t i2c;
    static axp_pmu_t pmu;
    static sunxi_dram_t dram;

    if (sunxi_serial_dt_read_stdout(&uart) != DRIVER_OK)
        return DRIVER_ERROR_INVALID;
    sunxi_serial_init(&uart);

    if (sunxi_i2c_dt_read_alias(&i2c, "i2c0") != DRIVER_OK ||
        pmu_axp2202_config(&pmu, &i2c) != DRIVER_OK)
        return DRIVER_ERROR_INVALID;

    sunxi_clk_init();
    sunxi_i2c_init(&i2c);
    if (pmu_axp2202_init(&pmu) != DRIVER_OK)
        return DRIVER_ERROR_INVALID;

    if (sunxi_dram_dt_read_alias(&dram, "dram0") != DRIVER_OK ||
        sunxi_dram_init(&dram) == 0U)
        return DRIVER_ERROR_INVALID;

    return DRIVER_OK;
}
```

## SoC Operations Table (`ops`) and PMU Exception

1. **SoC `ops` tables**: For subsystems with wide hardware variation across chips (such as `remoteproc`, `dram`, `psram`, and `sid`), the common driver layer binds against a single statically linked `extern const ..._ops_t` table rather than scanning `compatible` strings at runtime.
2. **Explicit PMU chip selection**: Because AXP PMIC register maps and power-up sequences differ substantially across chip models, PMU drivers are not auto-matched via DTS `compatible`. Applications call the concrete chip API directly (such as `pmu_axp2202_config(&pmu, &i2c)` or `pmu_axp1530_config(&pmu, &i2c)`), passing in the I2C controller populated from DTS.

## Per-Driver Log Levels

Through `drivers/log-level.mk`, SyterKit exposes independent Kconfig log thresholds for all 22 driver subsystems (`DRIVER_<SUBSYS>_LOG_GLOBAL`, `MUTE`, `ERROR`, `WARNING`, `INFO`, `DEBUG`, `TRACE`). This lets you raise verbosity for one driver without flooding the global serial console.
