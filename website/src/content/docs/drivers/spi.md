---
title: SPI 总线控制器驱动
description: 全志通用 SPI 控制器（支持单/双/四线 IO、片选管理、动态设频与 SPI-NOR/NAND/LCD 驱动底座）
---

`drivers/spi/spi.c` 实现了全志通用 SPI 主机控制器驱动，支持标准单线（Single）、双线（Dual）与四线（Quad）传输模式，支持软件/硬件片选控制，是 `spi-nor`、`spi-nand` 及 `spi_lcd` 应用的底层总线驱动。

## SPI 传输流程

```mermaid
flowchart LR
    DT["spi-dt.h 读取 sunxi_spi_t<br/>allwinner,sunxi-spi"] --> INIT["sunxi_spi_init(&spi)<br/>引脚复用/时钟复位/FIFO初始化"]
    INIT --> CLK["(可选) sunxi_spi_update_clk(&spi, hz)"]
    CLK --> CS["sunxi_spi_select(&spi, cs)<br/>选择片选通道"]
    CS --> XFER["sunxi_spi_transfer(&spi, mode, tx, txlen, rx, rxlen)<br/>执行半双工/全双工/Quad 传输"]
    XFER --> DIS["sunxi_spi_disable(&spi)"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_SPI`
- **DTS 绑定**：`dts/bindings/spi/allwinner,sunxi-spi.yaml`（`compatible = "allwinner,sunxi-spi"`）
- **DT 读取器**：`dts/include/dt-compatible/spi-dt.h`

## 核心 API 参考 (`include/drivers/spi/spi.h`)

| 函数签名 | 说明 |
| --- | --- |
| `int sunxi_spi_init(sunxi_spi_t *spi)` | 初始化 SPI 控制器时钟、引脚、模式（CPOL/CPHA）与默认频率 |
| `void sunxi_spi_disable(sunxi_spi_t *spi)` | 关闭 SPI 控制器并释放时钟 |
| `int sunxi_spi_update_clk(sunxi_spi_t *spi, uint32_t clk)` | 动态修改 SPI SCLK 频率（Hz） |
| `int sunxi_spi_select(sunxi_spi_t *spi, uint8_t chip_select)` | 切换激活的片选编号（CS0/CS1 等） |
| `int sunxi_spi_transfer(sunxi_spi_t *spi, spi_io_mode_t mode, void *txbuf, uint32_t txlen, void *rxbuf, uint32_t rxlen)` | 按指定 IO 模式（`SPI_IO_SINGLE`/`DUAL`/`QUAD`）执行发送与接收事务 |
