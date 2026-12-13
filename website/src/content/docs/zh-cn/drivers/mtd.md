---
title: MTD 闪存驱动 (SPI-NOR / SPIF-NOR / SPI-NAND)
description: 串行闪存抽象层：支持 JEDEC SFDP 自动识别、4 字节地址、SPIF XIP 原地执行与 SPI-NAND 坏块/ECC 读取
---

`drivers/mtd/` 包含三类串行闪存驱动，向上提供字节与块级读写擦除接口，向下分别对接通用 [SPI 控制器](/zh-cn/drivers/spi/)（`drivers/spi`）或专用 [SPIF 控制器](/zh-cn/drivers/spif/)（`drivers/spif`）。

## MTD 子系统架构图

```mermaid
flowchart TB
    APP["引导应用 (syter_boot_spi / syter_boot_sdnand)"] --> NOR["SPI-NOR (spi-nor.c)<br/>compatible: jedec,spi-nor<br/>支持 JEDEC SFDP 动态解析"]
    APP --> SNOR["SPIF-NOR (spif-nor.c)<br/>compatible: jedec,spi-nor<br/>支持硬件 XIP 映射执行"]
    APP --> NAND["SPI-NAND (spi-nand.c)<br/>compatible: spi-nand<br/>支持页缓存/片内 ECC/OOB"]

    NOR --> SPI["drivers/spi (通用 SPI 控制器)"]
    NAND --> SPI
    SNOR --> SPIF["drivers/spif (专用高速 SPIF 控制器)"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：
  - SPI NOR：`<drivers/mtd/spi-nor.h>`、`<dt-compatible/spi-nor-dt.h>`
  - SPI NAND：`<drivers/mtd/spi-nand.h>`、`<dt-compatible/spi-nand-dt.h>`
  - SPIF NOR：`<drivers/mtd/spif-nor.h>`、`<dt-compatible/spif-nor-dt.h>`
- **DTS Compatible**：`jedec,spi-nor`（SPI NOR 与 SPIF NOR）、`spi-nand`（SPI NAND）

| Kconfig 配置项 | 说明 |
| --- | --- |
| `CONFIG_DRIVER_MTD` | 启用 MTD 闪存子系统 |
| `CONFIG_DRIVER_MTD_SPI_NOR` | 启用基于通用 SPI 的 SPI-NOR 驱动 |
| `CONFIG_DRIVER_MTD_SPIF_NOR` | 启用基于专用 SPIF 控制器的 SPIF-NOR（含 XIP）驱动 |
| `CONFIG_DRIVER_MTD_SPI_NAND` | 启用 SPI-NAND 闪存驱动 |

## 接口说明

### SPI NOR（`spi_nor_t`，基于 `sunxi_spi_t`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int spi_nor_dt_read_alias(spi_nor_t *nor, const char *alias, sunxi_spi_t *spi)` | `alias` `[in]`：如 `"spinor0"`；`spi` `[in]`：父总线 `sunxi_spi_t *`。 | `nor` `[out]`：填充片选与频率。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int spi_nor_detect(spi_nor_t *nor)` | `nor` `[in,out]`：绑定到已初始化的 `sunxi_spi_t`。 | 填充 `nor->info`（ID、容量、指令集、SFDP）。成功返回 `0`，未检测到 Flash 返回 `-1`。 |
| `uint32_t spi_nor_read(spi_nor_t *nor, uint8_t *buf, uint32_t addr, uint32_t rxlen)` | `nor` `[in]`；`addr` `[in]`：字节偏移；`rxlen` `[in]`：读取长度。 | `buf` `[out]`：读回数据。返回实际读取字节数。 |
| `uint32_t spi_nor_read_block(spi_nor_t *nor, uint8_t *buf, uint32_t blk_no, uint32_t blk_cnt)` | `nor` `[in]`；`blk_no` `[in]`：起始块号；`blk_cnt` `[in]`：块数（单块大小 `nor->info.blksz`）。 | `buf` `[out]`：读回数据。返回实际读出块数。 |
| `uint32_t spi_nor_write(spi_nor_t *nor, const uint8_t *buf, uint32_t addr, uint32_t txlen)` | `nor` `[in]`；`buf` `[in]`：源数据；`addr` `[in]`：目标字节偏移（需预先擦除）；`txlen` `[in]`：写入字节数。 | 返回实际编程字节数，失败返回 `0`。 |

### SPI NAND（`spi_nand_t`，基于 `sunxi_spi_t`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int spi_nand_dt_read_alias(spi_nand_t *nand, const char *alias, sunxi_spi_t *spi)` | `alias` `[in]`：如 `"spinand0"`；`spi` `[in]`：父总线 `sunxi_spi_t *`。 | `nand` `[out]`：填充片选与频率。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int spi_nand_detect(spi_nand_t *nand)` | `nand` `[in,out]`：绑定到已初始化的 `sunxi_spi_t`。 | 填充 `nand->info`（页/OOB/块几何参数、IO 模式）。成功返回 `0`，失败返回 `-1`。 |
| `uint32_t spi_nand_read(spi_nand_t *nand, uint8_t *buf, uint32_t addr, uint32_t rxlen)` | `nand` `[in]`；`addr` `[in]`：字节偏移；`rxlen` `[in]`：读取字节数。 | `buf` `[out]`：读回数据。返回实际读取字节数。 |
| `uint32_t spi_nand_write(spi_nand_t *nand, const uint8_t *buf, uint32_t addr, uint32_t txlen)` | `nand` `[in]`；`buf` `[in]`：源数据；`addr` `[in]`：目标字节偏移（块须预先擦除，坏块由调用方管理）；`txlen` `[in]`：长度。 | 返回实际写入字节数，失败返回 `0`。 |

### SPIF NOR（`spif_nor_t`，基于 `sunxi_spif_t`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int spif_nor_dt_read_alias(spif_nor_t *nor, const char *alias, sunxi_spif_t *spif)` | `alias` `[in]`；`spif` `[in]`：父控制器 `sunxi_spif_t *`。 | `nor` `[out]`：填充 Flash 描述符。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int spif_nor_detect(spif_nor_t *nor)` | `nor` `[in,out]`：可选配置 `params_offset`（64 KiB 对齐训练区）与 `clear_block_protect`。 | 填充 `nor->info` 并执行可选采样训练。成功返回 `0`，失败返回 `DRIVER_ERROR_INVALID`。 |
| `uint32_t spif_nor_read(spif_nor_t *nor, uint8_t *buf, uint32_t addr, uint32_t rxlen)` | `nor` `[in]`；`addr` `[in]`；`rxlen` `[in]`。 | `buf` `[out]`。返回实际读取字节数。 |
| `uint32_t spif_nor_read_block(spif_nor_t *nor, uint8_t *buf, uint32_t blk_no, uint32_t blk_cnt)` | `nor` `[in]`；`blk_no` `[in]`；`blk_cnt` `[in]`。 | `buf` `[out]`。返回读出块数。 |
| `int spif_nor_erase(spif_nor_t *nor, uint32_t addr, uint32_t len)` | `nor` `[in]`；`addr` `[in]`、`len` `[in]`：按擦除块大小对齐（64 KiB / 32 KiB / 4 KiB）。 | 成功返回 `0`，失败返回负值。 |
| `uint32_t spif_nor_write(spif_nor_t *nor, const uint8_t *buf, uint32_t addr, uint32_t txlen)` | `nor` `[in]`；`buf` `[in]`；`addr` `[in]`（已擦除）；`txlen` `[in]`。 | 返回实际编程字节数，失败返回 `0`。 |
| `int spif_nor_xip_enable(spif_nor_t *nor, uint32_t offset, uint32_t len)` / `int spif_nor_xip_disable(spif_nor_t *nor)` | `offset` `[in]`：Flash 起始偏移；`len` `[in]`：映射窗口大小（`<= 32 MiB`）。 | 在 `SUNXI_SPIF_XIP_BASE` 开启或关闭 XIP 映射。成功返回 `0`，失败返回负值。 |

## 使用示例（SPIF NOR 读取与 XIP 映射）

```c
#include <drivers/mtd/spif-nor.h>
#include <dt-compatible/spif-dt.h>
#include <dt-compatible/spif-nor-dt.h>
#include <log.h>

int spif_nor_demo(void)
{
	static sunxi_spif_t spif0;
	static spif_nor_t nor;
	uint8_t buf[256];

	if (sunxi_spif_dt_read_alias(&spif0, "spif0") != DRIVER_OK ||
	    spif_nor_dt_read_alias(&nor, "spinor0", &spif0) != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	if (sunxi_spif_init(&spif0) != 0 || spif_nor_detect(&nor) != 0)
		return -1;

	pr_info("SPIF NOR: %s, %u bytes\n", nor.info.name, nor.info.capacity);
	uint32_t n = spif_nor_read(&nor, buf, 0x0, sizeof(buf));
	pr_info("Read %u bytes, first word=0x%08x\n", n, *(uint32_t *)buf);

	/* 将前 4 MiB 映射至 SUNXI_SPIF_XIP_BASE 直接读取 */
	if (spif_nor_xip_enable(&nor, 0, 4U * 1024U * 1024U) == 0) {
		uint32_t xip_word = *(const volatile uint32_t *)SUNXI_SPIF_XIP_BASE;
		pr_info("XIP first word=0x%08x\n", xip_word);
		spif_nor_xip_disable(&nor);
	}
	return DRIVER_OK;
}
```
