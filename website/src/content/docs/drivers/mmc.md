---
title: MMC / SD / SDHCI 存储驱动
description: 全志 SD/eMMC 控制器驱动分层架构、HS200/HS400 高速时序切换、自动采样点 Tuning 与完整 API
---

`drivers/mmc/` 实现了完整的 SD 卡与 eMMC 协议栈及全志 SDHCI 主机控制器驱动，支持 DMA 描述符传输、1/4/8-bit 总线宽度、DDR50、eMMC **HS200 / HS400** 高速模式切换以及自动采样相位校准（Tuning）。

## 分层架构图

```mermaid
flowchart TB
    FS["上层应用 / FatFS (lib/fatfs/diskio.c)"] --> BLK["块设备封装层<br/>drivers/mmc/sdcard.c (sdmmc_init / blk_read / blk_write)"]
    BLK --> CORE["SD/MMC 协议核心层<br/>drivers/mmc/core.c (CMD0~CMD55 / OCR / CSD / EXT_CSD)"]
    CORE --> HS["高速时序管理<br/>drivers/mmc/hs-timing.c (HS200 / HS400 / 降速保护)"]
    CORE --> TUNE["采样相位校准<br/>drivers/mmc/tuning.c (Sampling Delay Training)"]
    CORE --> SDHCI["全志 SDHCI 控制器层<br/>drivers/mmc/sdhci.c + host/mmc-generic.c"]
```

## 卡枚举与高速初始化流程

```mermaid
flowchart LR
    A["sunxi_sdhci_init()<br/>引脚/时钟/复位"] --> B["CMD0 复位 + CMD8 电压探测"]
    B --> C["ACMD41 (SD) 或 CMD1 (eMMC) 激活"]
    C --> D["CMD2/CMD3 获取 CID 与 RCA"]
    D --> E["CMD9 读 CSD + CMD7 选中卡"]
    E --> F["切换总线位宽 (4/8-bit) 与高速模式<br/>(SD HS / eMMC HS200 / HS400)"]
    F --> G["(可选) CONFIG_DRIVER_MMC_TUNING<br/>扫描最佳采样相位窗口"]
    G --> H["就绪: sdmmc_blk_read / sdmmc_blk_write"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_MMC`、`CONFIG_DRIVER_MMC_TUNING`（启用高速相位校准）、`CONFIG_DRIVER_MMC_SHOW_TRAINING`（打印相位训练窗口图）
- **DTS 绑定**：`dts/bindings/mmc/allwinner,sunxi-mmc.yaml`（`compatible = "allwinner,sunxi-mmc"`）
- **DT 读取器**：`dts/include/dt-compatible/mmc-dt.h`

## 核心 API 参考 (`include/drivers/mmc/`)

| 函数签名 | 所在头文件 | 说明 |
| --- | --- | --- |
| `int sunxi_sdhci_init(sunxi_sdhci_t *sdhci)` | `sdhci.h` | 初始化 SDHCI 控制器硬件、时钟与引脚 |
| `int sdmmc_init(sdmmc_pdata_t *data, sunxi_sdhci_t *hci)` | `sdcard.h` | 完成 SD/eMMC 卡枚举并绑定块设备上下文 |
| `uint32_t sdmmc_blk_read(sdmmc_pdata_t *data, uint8_t *buf, uint32_t blkno, uint32_t blkcnt)` | `sdcard.h` | 读取指定起始扇区起的连续块（每块 512B） |
| `uint32_t sdmmc_blk_write(sdmmc_pdata_t *data, uint8_t *buf, uint32_t blkno, uint32_t blkcnt)` | `sdcard.h` | 写入指定起始扇区起的连续块 |
| `int sunxi_mmc_init(void *sdhci_hdl)` | `mmc.h` | 协议层卡初始化核心入口 |
| `uint32_t sunxi_mmc_blk_read / write(void *sdhci, void *dst, uint32_t start, uint32_t blkcnt)` | `mmc.h` | 协议层底层块读写 |
| `int sunxi_mmc_mmc_prepare_hs200 / switch_hs200(sunxi_sdhci_t *sdhci, ...)` | `hs-timing.h` | 切换 eMMC 至 HS200 模式 |
| `int sunxi_mmc_mmc_prepare_hs400 / switch_hs400(sunxi_sdhci_t *sdhci, ...)` | `hs-timing.h` | 切换 eMMC 至 HS400 模式 |
