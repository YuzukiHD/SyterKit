---
title: 驱动总览与通用接口
description: SyterKit 全部 22 个外设驱动子系统的分类地图、通用返回码与独立日志配置
---

SyterKit 共内置 **22 个外设驱动子系统**，覆盖从基础时钟/串口到高速 UFS/PCIe/MIPI-DSI/USB FEL 的全栈硬件能力。所有驱动均遵循静态实例化、显式初始化与 `dt2c` 编译期设备树绑定原则。

## 22 个驱动子系统全景图

```mermaid
flowchart TB
    subgraph CoreHW["核心基础与平台驱动 (7)"]
        CLK["CLK (时钟与复位)"]
        GPIO["GPIO / Pinctrl (v1~v4)"]
        INTC["INTC (GIC / PLIC / CLIC)"]
        SERIAL["Serial / UART"]
        RTC["RTC (实时时钟与启动标志)"]
        SID["SID (安全 ID / eFuse)"]
        SOC["SoC (芯片平台识别)"]
    end

    subgraph MemPwr["内存与电源管理 (3)"]
        DRAM["DRAM (DDR 校准初始化)"]
        PSRAM["PSRAM (片上/外置伪静态内存)"]
        PMU["PMU (AXP1530/2101/2202/333/8191)"]
    end

    subgraph BusStore["总线与存储外设 (8)"]
        I2C["I2C / TWI"]
        SPI["SPI 通用总线"]
        SPIF["SPIF 专用闪存控制器"]
        DMA["DMA 直接内存访问"]
        PWM["PWM 脉宽调制"]
        MMC["MMC / SD / SDHCI"]
        MTD["MTD (SPI-NOR / SPIF-NOR / SPI-NAND)"]
        UFS["UFS / UFSHC / SCSI"]
    end

    subgraph HighSpeed["高速外设、显示与异构多核 (4)"]
        DISP["Display (DE / TCON / DSI / DPHY / Panel)"]
        USB["USB (Device / WinUSB / FEL)"]
        PCIE["PCIe (RC / EP / PHY)"]
        RPROC["RemoteProc (E907 / C906 / HiFi4 / AR100 / A27L2)"]
    end
```

## 驱动目录总表

| 子系统 | 源码目录 | 公共头文件 | DTS `compatible` | 文档链接 |
| --- | --- | --- | --- | --- |
| **CLK** | `drivers/clk/` | `include/drivers/clk/clk.h` | SoC 静态链接 | [CLK 驱动](/drivers/clk/) |
| **Display** | `drivers/display/` | `include/drivers/display/display.h` | `allwinner,sunxi-display` 等 11 项 | [Display 驱动](/drivers/display/) |
| **DMA** | `drivers/dma/` | `include/drivers/dma/dma.h` | `allwinner,sunxi-dma` | [DMA 驱动](/drivers/dma/) |
| **DRAM** | `drivers/dram/` | `include/drivers/dram/dram.h` | `allwinner,sunxi-dram` | [DRAM 驱动](/drivers/dram/) |
| **GPIO** | `drivers/gpio/` | `include/drivers/gpio/gpio.h` | `allwinner,sunxi-pinctrl` | [GPIO 驱动](/drivers/gpio/) |
| **I2C** | `drivers/i2c/` | `include/drivers/i2c/i2c.h` | `allwinner,sunxi-i2c` | [I2C 驱动](/drivers/i2c/) |
| **INTC** | `drivers/intc/` | `include/drivers/intc/*.h` | `arm,gic-400`, `allwinner,sunxi-plic`, `thead,c900-clic` | [INTC 驱动](/drivers/intc/) |
| **MMC** | `drivers/mmc/` | `include/drivers/mmc/*.h` | `allwinner,sunxi-mmc` | [MMC 驱动](/drivers/mmc/) |
| **MTD** | `drivers/mtd/` | `include/drivers/mtd/*.h` | `jedec,spi-nor`, `spi-nand` | [MTD 驱动](/drivers/mtd/) |
| **PCIe** | `drivers/pcie/` | `include/drivers/pcie/*.h` | `allwinner,sun55iw6-pcie-rc/ep` | [PCIe 驱动](/drivers/pcie/) |
| **PMU** | `drivers/pmu/` | `include/drivers/pmu/axp.h` | 应用层显式芯片 API | [PMU 驱动](/drivers/pmu/) |
| **PSRAM** | `drivers/psram/` | `include/drivers/psram/psram.h` | `allwinner,sunxi-psram`, `allwinner,sun252iw1-sqpi-psram` | [PSRAM 驱动](/drivers/psram/) |
| **PWM** | `drivers/pwm/` | `include/drivers/pwm/pwm.h` | `allwinner,sunxi-pwm` | [PWM 驱动](/drivers/pwm/) |
| **RemoteProc** | `drivers/remoteproc/` | `include/drivers/remoteproc/remoteproc.h` | `allwinner,sun*-{e907,c906,hifi4,ar100,a27l2}` | [RemoteProc 驱动](/drivers/remoteproc/) |
| **RTC** | `drivers/rtc/` | `include/drivers/rtc/rtc.h` | `allwinner,sunxi-rtc` | [RTC 驱动](/drivers/rtc/) |
| **Serial** | `drivers/serial/` | `include/drivers/serial/serial.h` | `allwinner,sunxi-uart` | [Serial 驱动](/drivers/serial/) |
| **SID** | `drivers/sid/` | `include/drivers/sid/sid.h` | `allwinner,sunxi-sid` | [SID 驱动](/drivers/sid/) |
| **SoC** | `drivers/soc/` | `include/drivers/soc/soc.h` | `allwinner,soc` | [SoC 驱动](/drivers/soc/) |
| **SPI** | `drivers/spi/` | `include/drivers/spi/spi.h` | `allwinner,sunxi-spi` | [SPI 驱动](/drivers/spi/) |
| **SPIF** | `drivers/spif/` | `include/drivers/spif/spif.h` | `allwinner,sunxi-spif` | [SPIF 驱动](/drivers/spif/) |
| **UFS** | `drivers/ufs/` | `include/drivers/ufs/*.h` | `allwinner,sunxi-ufs` | [UFS 驱动](/drivers/ufs/) |
| **USB** | `drivers/usb/` | `include/drivers/usb/*.h` | 平台配置结构体 | [USB 驱动](/drivers/usb/) |
