---
title: SPIF 专用闪存控制器驱动
description: 高速 SPI Flash 控制器 (SPIF v0/v1/v2) 架构、spi_mem_op 事务模型与硬件 XIP 映射 API
---

`drivers/spif/` 面向**专用高速 SPI Flash 控制器（SPIF）**实现驱动，按硬件版本区分 V0、V1 与 V2。相比通用 SPI，SPIF 原生支持 `spi_mem_op` 结构化传输（命令/地址/模式/空周期/数据）、DMA 描述符高速读写、DTR 双沿采样、采样延迟校准、1-1-4 / 1-4-4 / 4-4-4 指令格式，以及只读内存映射 XIP（`SUNXI_SPIF_XIP_BASE` = `0x0e000000`，最大 `32 MiB`）。

## 架构与 `spi_mem_op` 事务模型

```mermaid
flowchart TB
    MTD["drivers/mtd/spif-nor/spif-nor.c"] --> CORE["drivers/spif/spif-sunxi.c<br/>sunxi_spif_exec_op(spif, &op)"]
    CORE --> OP["struct spi_mem_op<br/>cmd (opcode/buswidth) + addr (val/nbytes) + dummy + data (dir/buf/nbytes)"]
    CORE --> VER["硬件版本适配<br/>SPIF_V0 / SPIF_V1 / SPIF_V2"]
    CORE --> XIP["XIP 模式<br/>sunxi_spif_xip_enable / disable"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/spif/spif.h>`、`<dt-compatible/spif-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_SPIF`、`CONFIG_DRIVER_SPIF_V0` / `CONFIG_DRIVER_SPIF_V1` / `CONFIG_DRIVER_SPIF_V2`
- **DTS 绑定**：`dts/bindings/spif/allwinner,sunxi-spif.yaml`（`compatible = "allwinner,sunxi-spif"`）
- **DT 读取器**：`dts/include/dt-compatible/spif-dt.h`

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_spif_dt_read_alias(sunxi_spif_t *spif, const char *alias)` | `alias` `[in]`：如 `"spif0"`。 | `spif` `[out]`：填充 SPIF 配置。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int sunxi_spif_init(sunxi_spif_t *spif)` | `spif` `[in,out]`：SPIF 实例。 | 成功返回 `0`，失败返回负值。 |
| `void sunxi_spif_disable(sunxi_spif_t *spif)` | `spif` `[in,out]`：SPIF 实例。 | 无。关闭控制器与时钟。 |
| `int sunxi_spif_select(sunxi_spif_t *spif, uint8_t chip_select)` | `spif` `[in,out]`；`chip_select` `[in]`：片选号。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_spif_update_clk(sunxi_spif_t *spif, uint32_t speed_hz)` | `spif` `[in,out]`；`speed_hz` `[in]`：目标频率（`187500..150000000` Hz）。 | 成功返回 `0`（更新 `spif->actual_speed_hz`），失败返回负值。 |
| `int sunxi_spif_set_config(sunxi_spif_t *spif, const struct spif_cfg *cfg)` | `spif` `[in,out]`；`cfg` `[in]`：通过 `valid` 位掩码（`SPIF_CFG_*`）选择速率、DTR、采样模式与采样延迟。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_spif_exec_op(sunxi_spif_t *spif, const struct spi_mem_op *op)` | `spif` `[in]`；`op` `[in]`：命令/地址/dummy/数据描述符（`SPI_MEM_NO_DATA`、`SPI_MEM_DATA_IN`、`SPI_MEM_DATA_OUT`）。 | 当 `dir == SPI_MEM_DATA_IN` 时数据写入 `op->data.buf.in`。成功返回 `0`，失败返回负值。 |
| `int sunxi_spif_xip_enable(sunxi_spif_t *spif, const struct spi_mem_op *op, uint32_t len)` | `spif` `[in]`；`op` `[in]`：读命令模板（`op->addr.val` 为 Flash 起始偏移）；`len` `[in]`：映射长度（`<= SUNXI_SPIF_XIP_SIZE`）。 | 将 Flash 只读映射至 `SUNXI_SPIF_XIP_BASE`。成功返回 `0`，失败返回负值。XIP 开启期间禁止执行其他命令。 |
| `int sunxi_spif_xip_disable(sunxi_spif_t *spif)` | `spif` `[in]`。 | 成功返回 `0`，失败返回负值。 |

## 使用示例

```c
#include <drivers/spif/spif.h>
#include <dt-compatible/spif-dt.h>
#include <log.h>

int spif_read_id_demo(void)
{
	static sunxi_spif_t spif;
	uint8_t id[3] = { 0 };

	if (sunxi_spif_dt_read_alias(&spif, "spif0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	if (sunxi_spif_init(&spif) != 0)
		return -1;

	struct spi_mem_op op = {
		.cmd  = { .nbytes = 1, .buswidth = SPI_MEM_BUSWIDTH_1, .opcode = 0x9f },
		.data = {
			.buswidth = SPI_MEM_BUSWIDTH_1,
			.dir      = SPI_MEM_DATA_IN,
			.nbytes   = sizeof(id),
			.buf.in   = id,
		},
	};
	if (sunxi_spif_exec_op(&spif, &op) != 0)
		return -1;

	pr_info("SPIF flash ID: %02x %02x %02x\n", id[0], id[1], id[2]);
	return DRIVER_OK;
}
```
