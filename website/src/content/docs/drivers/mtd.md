---
title: MTD 闪存驱动 (SPI-NOR / SPIF-NOR / SPI-NAND)
description: SyterKit 闪存抽象层：支持 JEDEC SFDP 自动识别、4 字节地址、SPIF XIP 原地执行与 SPI-NAND 坏块/ECC 读取
---

`drivers/mtd/` 实现了三大类串行闪存存储设备驱动，向上提供字节与块级读写擦除接口，向下分别对接通用 `drivers/spi` 或专用 `drivers/spif` 硬件控制器。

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

## Kconfig 配置选项

| 配置项 | 说明 |
| --- | --- |
| `CONFIG_DRIVER_MTD` | 启用 MTD 闪存子系统 |
| `CONFIG_DRIVER_MTD_SPI_NOR` | 启用基于通用 SPI 的 SPI-NOR 驱动 |
| `CONFIG_DRIVER_MTD_SPIF_NOR` | 启用基于专用 SPIF 控制器的 SPIF-NOR（含 XIP）驱动 |
| `CONFIG_DRIVER_MTD_SPI_NAND` | 启用 SPI-NAND 闪存驱动 |

## 核心 API 参考 (`include/drivers/mtd/`)

### 1. SPI-NOR (`spi-nor.h`)
| 函数签名 | 说明 |
| --- | --- |
| `int spi_nor_detect(spi_nor_t *nor)` | 读取 JEDEC ID 与 SFDP 参数表，识别容量、扇区大小与 Quad/Dual 模式 |
| `uint32_t spi_nor_read(spi_nor_t *nor, uint8_t *buf, uint32_t addr, uint32_t rxlen)` | 从任意字节地址读取数据 |
| `uint32_t spi_nor_read_block(spi_nor_t *nor, uint8_t *buf, uint32_t blk_no, uint32_t blk_cnt)` | 按块编号批量读取 |
| `uint32_t spi_nor_write(spi_nor_t *nor, const uint8_t *buf, uint32_t addr, uint32_t txlen)` | 页编程写入数据 |

### 2. SPIF-NOR (`spif-nor.h`)
| 函数签名 | 说明 |
| --- | --- |
| `int spif_nor_detect(spif_nor_t *nor)` | 通过 SPIF 控制器探测 NOR Flash 参数 |
| `uint32_t spif_nor_read / read_block / write(...)` | 高速单/双/四线读写 |
| `int spif_nor_erase(spif_nor_t *nor, uint32_t addr, uint32_t len)` | 擦除指定地址范围扇区 |
| `int spif_nor_xip_enable(spif_nor_t *nor, uint32_t offset, uint32_t len)` / `spif_nor_xip_disable(spif_nor_t *nor)` | 开启或关闭 SPIF 内存映射 XIP 模式 |

### 3. SPI-NAND (`spi-nand.h`)
| 函数签名 | 说明 |
| --- | --- |
| `int spi_nand_detect(spi_nand_t *nand)` | 探测 SPI-NAND ID、页大小、块大小并初始化片内 ECC |
| `uint32_t spi_nand_read(spi_nand_t *nand, uint8_t *buf, uint32_t addr, uint32_t rxlen)` | 带 ECC 校验读取指定偏移数据 |
| `uint32_t spi_nand_write(spi_nand_t *nand, const uint8_t *buf, uint32_t addr, uint32_t txlen)` | 向 SPI-NAND 写入数据 |
