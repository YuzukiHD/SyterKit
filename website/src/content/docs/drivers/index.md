---
title: Drivers Overview & Common Interfaces
description: Subsystem map of all 22 SyterKit peripheral drivers, common status codes, and compile-time device-tree reader conventions
---

SyterKit includes **22 peripheral driver subsystems**, spanning core platform bring-up (clocks, GPIO, UART, interrupt controllers) through high-speed storage, display, USB, PCIe, and heterogeneous coprocessors. Every driver uses static device structures, explicit initialization, and compile-time device-tree bindings via `dt2c`. See the [Driver Model](/architecture/driver-model/) and [Compile-Time Device Tree (dt2c)](/architecture/devicetree/) pages for architectural background.

## Subsystem Map

```mermaid
flowchart TB
    subgraph CoreHW["Core Platform Drivers (7)"]
        CLK["CLK (Clock & Reset)"]
        GPIO["GPIO / Pinctrl (v1-v4)"]
        INTC["INTC (GIC / PLIC / CLIC)"]
        SERIAL["Serial / UART"]
        RTC["RTC (Scratch Registers & Boot Flags)"]
        SID["SID (Security ID / eFuse)"]
        SOC["SoC (Platform Identification)"]
    end

    subgraph MemPwr["Memory & Power Management (3)"]
        DRAM["DRAM (DDR Calibration & Init)"]
        PSRAM["PSRAM (On-Chip / External PSRAM)"]
        PMU["PMU (AXP1530/2101/2202/333/8191)"]
    end

    subgraph BusStore["Buses & Storage (8)"]
        I2C["I2C / TWI"]
        SPI["SPI Bus Controller"]
        SPIF["SPIF Dedicated Flash Controller"]
        DMA["DMA Controller"]
        PWM["PWM Controller"]
        MMC["MMC / SD / SDHCI"]
        MTD["MTD (SPI-NOR / SPIF-NOR / SPI-NAND)"]
        UFS["UFS / UFSHC / SCSI"]
    end

    subgraph HighSpeed["High-Speed I/O, Display & Coprocessors (4)"]
        DISP["Display (DE / TCON / DSI / DPHY / Panel)"]
        USB["USB (Device / WinUSB / FEL)"]
        PCIE["PCIe (RC / EP / PHY)"]
        RPROC["RemoteProc (E907 / C906 / HiFi4 / AR100 / A27L2)"]
    end
```

## Common Status Codes

Defined in `include/driver.h`:

| Constant | Value | Meaning |
| --- | --- | --- |
| `DRIVER_OK` | `0` | Operation succeeded |
| `DRIVER_ERROR_INVALID` | `-1` | Invalid argument, missing/invalid DT node, or unsupported hardware state |
| `DRIVER_ERROR_EXISTS` | `-2` | Resource or registration already exists |

Some specialized subsystems define additional negative status codes (such as `UFSHC_ERR_*`, `PCIE_ERR_*`, `NO_CARD_ERR`, `TIMEOUT`, and `SUNXI_USB_REQ_*`), documented on their respective pages.

## Device-Tree Reader Convention

Every driver subsystem exposes C headers under `include/drivers/<subsystem>/` and optional compile-time device-tree readers under `dts/include/dt-compatible/<name>-dt.h`. Applications allocate device structures statically (or in DRAM), populate them from the compiled device tree (or manually), and call the driver functions directly.

Most DT headers provide two `static inline __attribute__((always_inline))` helpers:

- `*_dt_read_config(dev, int node)`: parses a specific compiled-tree node offset into `dev`. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`.
- `*_dt_read_alias(dev, const char *alias)`: resolves `/aliases/<alias>` (for example `"i2c0"`, `"mmc0"`, `"display0"`) and calls `*_dt_read_config()`.

## Driver Directory

| Subsystem | Source Directory | Public Header | DTS `compatible` | Documentation |
| --- | --- | --- | --- | --- |
| **CLK** | `drivers/clk/` | `include/drivers/clk/clk.h` | Statically linked per SoC | [CLK Driver](/drivers/clk/) |
| **Display** | `drivers/display/` | `include/drivers/display/display.h` | `allwinner,sunxi-display` and 10 related nodes | [Display Driver](/drivers/display/) |
| **DMA** | `drivers/dma/` | `include/drivers/dma/dma.h` | `allwinner,sunxi-dma` | [DMA Driver](/drivers/dma/) |
| **DRAM** | `drivers/dram/` | `include/drivers/dram/dram.h` | `allwinner,sunxi-dram` | [DRAM Driver](/drivers/dram/) |
| **GPIO** | `drivers/gpio/` | `include/drivers/gpio/gpio.h` | `allwinner,sunxi-pinctrl` | [GPIO Driver](/drivers/gpio/) |
| **I2C** | `drivers/i2c/` | `include/drivers/i2c/i2c.h` | `allwinner,sunxi-i2c` | [I2C Driver](/drivers/i2c/) |
| **INTC** | `drivers/intc/` | `include/drivers/intc/*.h` | `arm,gic-400`, `allwinner,sunxi-plic`, `thead,c900-clic` | [INTC Driver](/drivers/intc/) |
| **MMC** | `drivers/mmc/` | `include/drivers/mmc/*.h` | `allwinner,sunxi-mmc` | [MMC Driver](/drivers/mmc/) |
| **MTD** | `drivers/mtd/` | `include/drivers/mtd/*.h` | `jedec,spi-nor`, `spi-nand` | [MTD Driver](/drivers/mtd/) |
| **PCIe** | `drivers/pcie/` | `include/drivers/pcie/*.h` | `allwinner,sun55iw6-pcie-rc/ep` | [PCIe Driver](/drivers/pcie/) |
| **PMU** | `drivers/pmu/` | `include/drivers/pmu/axp.h` | Explicit per-PMIC API | [PMU Driver](/drivers/pmu/) |
| **PSRAM** | `drivers/psram/` | `include/drivers/psram/psram.h` | `allwinner,sunxi-psram`, `allwinner,sun252iw1-sqpi-psram` | [PSRAM Driver](/drivers/psram/) |
| **PWM** | `drivers/pwm/` | `include/drivers/pwm/pwm.h` | `allwinner,sunxi-pwm` | [PWM Driver](/drivers/pwm/) |
| **RemoteProc** | `drivers/remoteproc/` | `include/drivers/remoteproc/remoteproc.h` | `allwinner,sun*-{e907,c906,hifi4,ar100,a27l2}` | [RemoteProc Driver](/drivers/remoteproc/) |
| **RTC** | `drivers/rtc/` | `include/drivers/rtc/rtc.h` | `allwinner,sunxi-rtc` | [RTC Driver](/drivers/rtc/) |
| **Serial** | `drivers/serial/` | `include/drivers/serial/serial.h` | `allwinner,sunxi-uart` | [Serial Driver](/drivers/serial/) |
| **SID** | `drivers/sid/` | `include/drivers/sid/sid.h` | `allwinner,sunxi-sid` | [SID Driver](/drivers/sid/) |
| **SoC** | `drivers/soc/` | `include/drivers/soc/soc.h` | `allwinner,soc` | [SoC Driver](/drivers/soc/) |
| **SPI** | `drivers/spi/` | `include/drivers/spi/spi.h` | `allwinner,sunxi-spi` | [SPI Driver](/drivers/spi/) |
| **SPIF** | `drivers/spif/` | `include/drivers/spif/spif.h` | `allwinner,sunxi-spif` | [SPIF Driver](/drivers/spif/) |
| **UFS** | `drivers/ufs/` | `include/drivers/ufs/*.h` | `allwinner,sunxi-ufs` | [UFS Driver](/drivers/ufs/) |
| **USB** | `drivers/usb/` | `include/drivers/usb/*.h` | Platform config struct | [USB Driver](/drivers/usb/) |
