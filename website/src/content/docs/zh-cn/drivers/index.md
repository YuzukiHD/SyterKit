---
title: 驱动总览与通用接口
description: SyterKit 22 个外设驱动子系统的分类地图、通用返回码与编译期设备树读取约定
---

SyterKit 内置 **22 个外设驱动子系统**，覆盖时钟、串口、GPIO、中断控制器，以及存储、显示、USB、PCIe 和异构协处理器等外设。所有驱动均采用静态结构体实例化、显式初始化和 `dt2c` 编译期设备树绑定。设计细节见 [驱动模型](/zh-cn/architecture/driver-model/) 与 [编译期设备树 (dt2c)](/zh-cn/architecture/devicetree/)。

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

## 通用状态码

定义于 `include/driver.h`：

| 常量 | 值 | 含义 |
| --- | --- | --- |
| `DRIVER_OK` | `0` | 操作成功 |
| `DRIVER_ERROR_INVALID` | `-1` | 参数无效、设备树节点缺失或配置非法、硬件状态不支持 |
| `DRIVER_ERROR_EXISTS` | `-2` | 资源或注册项已存在 |

部分专用子系统定义了额外的负值错误码（例如 `UFSHC_ERR_*`、`PCIE_ERR_*`、`NO_CARD_ERR`、`TIMEOUT`、`SUNXI_USB_REQ_*`），详见各对应章节。

## 设备树读取约定

每个驱动子系统在 `include/drivers/<subsystem>/` 下提供显式 C 头文件，并在 `dts/include/dt-compatible/<name>-dt.h` 下提供可选的编译期设备树读取函数。应用程序静态分配（或在内存中分配）设备结构体，从编译期设备树或手动填入参数后直接调用驱动函数。

大部分设备树头文件提供两个 `static inline __attribute__((always_inline))` 辅助函数：

- `*_dt_read_config(dev, int node)`：将编译期设备树中指定节点偏移的属性解析到 `dev`。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。
- `*_dt_read_alias(dev, const char *alias)`：按 `/aliases/<alias>`（如 `"i2c0"`、`"mmc0"`、`"display0"`）查找节点并调用 `*_dt_read_config()`。

## 驱动目录总表

| 子系统 | 源码目录 | 公共头文件 | DTS `compatible` | 文档链接 |
| --- | --- | --- | --- | --- |
| **CLK** | `drivers/clk/` | `include/drivers/clk/clk.h` | SoC 静态链接 | [CLK 驱动](/zh-cn/drivers/clk/) |
| **Display** | `drivers/display/` | `include/drivers/display/display.h` | `allwinner,sunxi-display` 等 11 项 | [Display 驱动](/zh-cn/drivers/display/) |
| **DMA** | `drivers/dma/` | `include/drivers/dma/dma.h` | `allwinner,sunxi-dma` | [DMA 驱动](/zh-cn/drivers/dma/) |
| **DRAM** | `drivers/dram/` | `include/drivers/dram/dram.h` | `allwinner,sunxi-dram` | [DRAM 驱动](/zh-cn/drivers/dram/) |
| **GPIO** | `drivers/gpio/` | `include/drivers/gpio/gpio.h` | `allwinner,sunxi-pinctrl` | [GPIO 驱动](/zh-cn/drivers/gpio/) |
| **I2C** | `drivers/i2c/` | `include/drivers/i2c/i2c.h` | `allwinner,sunxi-i2c` | [I2C 驱动](/zh-cn/drivers/i2c/) |
| **INTC** | `drivers/intc/` | `include/drivers/intc/*.h` | `arm,gic-400`, `allwinner,sunxi-plic`, `thead,c900-clic` | [INTC 驱动](/zh-cn/drivers/intc/) |
| **MMC** | `drivers/mmc/` | `include/drivers/mmc/*.h` | `allwinner,sunxi-mmc` | [MMC 驱动](/zh-cn/drivers/mmc/) |
| **MTD** | `drivers/mtd/` | `include/drivers/mtd/*.h` | `jedec,spi-nor`, `spi-nand` | [MTD 驱动](/zh-cn/drivers/mtd/) |
| **PCIe** | `drivers/pcie/` | `include/drivers/pcie/*.h` | `allwinner,sun55iw6-pcie-rc/ep` | [PCIe 驱动](/zh-cn/drivers/pcie/) |
| **PMU** | `drivers/pmu/` | `include/drivers/pmu/axp.h` | 应用层显式芯片 API | [PMU 驱动](/zh-cn/drivers/pmu/) |
| **PSRAM** | `drivers/psram/` | `include/drivers/psram/psram.h` | `allwinner,sunxi-psram`, `allwinner,sun252iw1-sqpi-psram` | [PSRAM 驱动](/zh-cn/drivers/psram/) |
| **PWM** | `drivers/pwm/` | `include/drivers/pwm/pwm.h` | `allwinner,sunxi-pwm` | [PWM 驱动](/zh-cn/drivers/pwm/) |
| **RemoteProc** | `drivers/remoteproc/` | `include/drivers/remoteproc/remoteproc.h` | `allwinner,sun*-{e907,c906,hifi4,ar100,a27l2}` | [RemoteProc 驱动](/zh-cn/drivers/remoteproc/) |
| **RTC** | `drivers/rtc/` | `include/drivers/rtc/rtc.h` | `allwinner,sunxi-rtc` | [RTC 驱动](/zh-cn/drivers/rtc/) |
| **Serial** | `drivers/serial/` | `include/drivers/serial/serial.h` | `allwinner,sunxi-uart` | [Serial 驱动](/zh-cn/drivers/serial/) |
| **SID** | `drivers/sid/` | `include/drivers/sid/sid.h` | `allwinner,sunxi-sid` | [SID 驱动](/zh-cn/drivers/sid/) |
| **SoC** | `drivers/soc/` | `include/drivers/soc/soc.h` | `allwinner,soc` | [SoC 驱动](/zh-cn/drivers/soc/) |
| **SPI** | `drivers/spi/` | `include/drivers/spi/spi.h` | `allwinner,sunxi-spi` | [SPI 驱动](/zh-cn/drivers/spi/) |
| **SPIF** | `drivers/spif/` | `include/drivers/spif/spif.h` | `allwinner,sunxi-spif` | [SPIF 驱动](/zh-cn/drivers/spif/) |
| **UFS** | `drivers/ufs/` | `include/drivers/ufs/*.h` | `allwinner,sunxi-ufs` | [UFS 驱动](/zh-cn/drivers/ufs/) |
| **USB** | `drivers/usb/` | `include/drivers/usb/*.h` | 平台配置结构体 | [USB 驱动](/zh-cn/drivers/usb/) |
