---
title: SPIF 专用闪存控制器驱动
description: 全志高速 SPI Flash Controller (SPIF v0/v1/v2) 架构、spi_mem_op 事务模型与硬件 XIP 映射 API
---

`drivers/spif/` 针对全志较新 SoC 配备的**专用高速 SPI Flash 控制器（SPIF）**实现驱动（区分 V0 / V1 / V2 硬件版本）。相比通用 SPI，SPIF 原生支持 **DMA 描述符高速读写**、**DTR 双沿采样**、**1-1-4 / 1-4-4 / 4-4-4 指令格式**以及**内存映射 XIP（eXecute In Place）**。

## 架构与 `spi_mem_op` 事务模型

```mermaid
flowchart TB
    MTD["drivers/mtd/spif-nor/spif-nor.c"] --> CORE["drivers/spif/spif-sunxi.c<br/>sunxi_spif_exec_op(spif, &op)"]
    CORE --> OP["struct spi_mem_op<br/>cmd (opcode/buswidth) + addr (val/nbytes) + dummy + data (dir/buf/nbytes)"]
    CORE --> VER["硬件版本适配<br/>SPIF_V0 / SPIF_V1 / SPIF_V2"]
    CORE --> XIP["XIP 模式<br/>sunxi_spif_xip_enable / disable"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_SPIF`、`CONFIG_DRIVER_SPIF_V0` / `V1` / `V2`
- **DTS 绑定**：`dts/bindings/spif/allwinner,sunxi-spif.yaml`（`compatible = "allwinner,sunxi-spif"`）
- **DT 读取器**：`dts/include/dt-compatible/spif-dt.h`

## 核心 API 参考 (`include/drivers/spif/spif.h`)

| 函数签名 | 说明 |
| --- | --- |
| `int sunxi_spif_init(sunxi_spif_t *spif)` | 初始化 SPIF 控制器、引脚与时钟 |
| `void sunxi_spif_disable(sunxi_spif_t *spif)` | 停用 SPIF 控制器 |
| `int sunxi_spif_select(sunxi_spif_t *spif, uint8_t chip_select)` | 选择目标 Flash 片选 |
| `int sunxi_spif_update_clk(sunxi_spif_t *spif, uint32_t speed_hz)` | 设置 SPIF 总线时钟频率（Hz） |
| `int sunxi_spif_set_config(sunxi_spif_t *spif, const struct spif_cfg *cfg)` | 配置采样延时、总线模式与 DTR 参数 |
| `int sunxi_spif_exec_op(sunxi_spif_t *spif, const struct spi_mem_op *op)` | 执行标准 `spi_mem_op`（指令 + 地址 + Dummy + 数据阶段）事务 |
| `int sunxi_spif_xip_enable(sunxi_spif_t *spif, const struct spi_mem_op *op, uint32_t len)` / `sunxi_spif_xip_disable(...)` | 开启或关闭 SPIF 硬件内存映射 XIP 模式 |
