---
title: SPI 总线控制器驱动
description: 通用 SPI 控制器驱动，支持单/双/四线 IO、片选管理、动态设频与可选 DMA 接收
---

`drivers/spi/spi.c` 实现了通用 SPI 主机控制器驱动，支持单线（Single）、双线（Dual）与四线（Quad）传输模式，支持软件/硬件片选控制和可选的 DMA 接收通道，为 `spi-nor`、`spi-nand` 及 `spi_lcd` 提供底层总线传输。

## SPI 传输流程

```mermaid
flowchart LR
    DT["spi-dt.h 读取 sunxi_spi_t<br/>allwinner,sunxi-spi"] --> INIT["sunxi_spi_init(&spi)<br/>引脚复用/时钟复位/FIFO初始化"]
    INIT --> CLK["(可选) sunxi_spi_update_clk(&spi, hz)"]
    CLK --> CS["sunxi_spi_select(&spi, cs)<br/>选择片选通道"]
    CS --> XFER["sunxi_spi_transfer(&spi, mode, tx, txlen, rx, rxlen)<br/>执行半双工/全双工/Quad 传输"]
    XFER --> DIS["sunxi_spi_disable(&spi)"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/spi/spi.h>`、`<dt-compatible/spi-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_SPI`
- **DTS 绑定**：`dts/bindings/spi/allwinner,sunxi-spi.yaml`（`compatible = "allwinner,sunxi-spi"`）
- **DT 读取器**：`dts/include/dt-compatible/spi-dt.h`

## 关键类型

- `spi_io_mode_t`：`SPI_IO_SINGLE`、`SPI_IO_DUAL_RX`、`SPI_IO_QUAD_RX`、`SPI_IO_QUAD_IO`。
- `spi_speed_mode_t`：`SPI_LOW_FREQUENCY`（24 MHz）、`SPI_MOD_FREQUENCY`（50 MHz）、`SPI_HIGH_FREQUENCY`（60 MHz）、`SPI_MAX_FREQUENCY`（100 MHz）。
- `sunxi_spi_t`：基址、控制器 ID、时钟配置、引脚复用（CS/SCK/MISO/MOSI/WP/HOLD）与可选 `dma_handle`。

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_spi_dt_read_alias(sunxi_spi_t *spi, const char *alias, sunxi_dma_t *dma)` | `alias` `[in]`：如 `"spi0"`；`dma` `[in]`：匹配设备树 `dmas` 的已初始化 `sunxi_dma_t *`，仅用 PIO 时传 `NULL`。 | `spi` `[out]`：填充 SPI 配置。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int sunxi_spi_init(sunxi_spi_t *spi)` | `spi` `[in,out]`：SPI 实例。 | 成功返回 `0`，失败返回负值。初始化引脚、时钟、FIFO 与可选 DMA RX 通道。 |
| `void sunxi_spi_disable(sunxi_spi_t *spi)` | `spi` `[in,out]`：SPI 实例。 | 无。关闭 SPI 总线、释放 DMA 通道（若启用）并关闭时钟。 |
| `int sunxi_spi_update_clk(sunxi_spi_t *spi, uint32_t clk)` | `spi` `[in,out]`：SPI 实例；`clk` `[in]`：新总线频率（Hz）。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_spi_select(sunxi_spi_t *spi, uint8_t chip_select)` | `spi` `[in,out]`：SPI 实例；`chip_select` `[in]`：片选号。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_spi_transfer(sunxi_spi_t *spi, spi_io_mode_t mode, void *txbuf, uint32_t txlen, void *rxbuf, uint32_t rxlen)` | `spi` `[in]`；`mode` `[in]`：单/双/四线模式；`txbuf` `[in]`：发送缓冲（可为 `NULL`）；`txlen` `[in]`：发送长度；`rxlen` `[in]`：接收长度。 | `rxbuf` `[out]`：接收数据（`rxlen > 0` 时）。返回总传输字节数（`txlen + rxlen`），失败返回负值。 |

## 使用示例

```c
#include <drivers/spi/spi.h>
#include <dt-compatible/spi-dt.h>
#include <log.h>

int spi_jedec_id_demo(void)
{
	static sunxi_spi_t spi0;
	uint8_t tx[1] = { 0x9f }; /* JEDEC RDID */
	uint8_t rx[3] = { 0 };

	if (sunxi_spi_dt_read_alias(&spi0, "spi0", NULL) != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	if (sunxi_spi_init(&spi0) != 0)
		return -1;

	sunxi_spi_select(&spi0, 0);
	sunxi_spi_update_clk(&spi0, SPI_LOW_FREQUENCY);

	int xfer = sunxi_spi_transfer(&spi0, SPI_IO_SINGLE, tx, sizeof(tx), rx, sizeof(rx));
	if (xfer < 0)
		return -1;

	pr_info("SPI JEDEC ID: %02x %02x %02x\n", rx[0], rx[1], rx[2]);
	sunxi_spi_disable(&spi0);
	return DRIVER_OK;
}
```
