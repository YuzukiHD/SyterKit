---
title: MMC / SD / SDHCI 存储驱动
description: SD/eMMC 控制器驱动分层架构、HS200/HS400 高速时序切换、采样相位校准与 API 参考
---

`drivers/mmc/` 包含 SD 卡与 eMMC 协议栈及 SDHCI 主机控制器驱动，支持 DMA 描述符传输、1/4/8-bit 总线位宽、DDR50、eMMC **HS200 / HS400** 高速模式切换以及自动采样相位校准（Tuning），向上供 [FatFS](/zh-cn/components/lib/) 等模块按块读写。

## 分层架构图

```mermaid
flowchart TB
    FS["上层应用 / FatFS (lib/fatfs/diskio.c)"] --> BLK["块设备封装层<br/>drivers/mmc/sdcard.c (sdmmc_init / blk_read / blk_write)"]
    BLK --> CORE["SD/MMC 协议核心层<br/>drivers/mmc/core.c (CMD0~CMD55 / OCR / CSD / EXT_CSD)"]
    CORE --> HS["高速时序管理<br/>drivers/mmc/hs-timing.c (HS200 / HS400 / 降速保护)"]
    CORE --> TUNE["采样相位校准<br/>drivers/mmc/tuning.c (Sampling Delay Training)"]
    CORE --> SDHCI["SDHCI 主机控制器层<br/>drivers/mmc/sdhci.c + host/mmc-generic.c"]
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

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/mmc/sdhci.h>`、`<drivers/mmc/mmc.h>`、`<drivers/mmc/sdcard.h>`、`<drivers/mmc/tuning.h>`、`<dt-compatible/mmc-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_MMC`、`CONFIG_DRIVER_MMC_TUNING`（启用高速相位校准）、`CONFIG_DRIVER_MMC_SHOW_TRAINING`（打印相位训练窗口图）
- **DTS 绑定**：`dts/bindings/mmc/allwinner,sunxi-mmc.yaml`（`compatible = "allwinner,sunxi-mmc"`）
- **DT 读取器**：`dts/include/dt-compatible/mmc-dt.h`

## 错误码

定义于 `<drivers/mmc/mmc.h>`：`NO_CARD_ERR`（`-16`）、`UNUSABLE_ERR`（`-17`）、`COMM_ERR`（`-18`）、`TIMEOUT`（`-19`）。

## 接口说明

### 高层卡/块读写接口（`sdcard.h` 与 `mmc.h`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_sdhci_dt_read_alias(sunxi_sdhci_t *sdhci, const char *alias)` | `alias` `[in]`：设备树别名（如 `"mmc0"`、`"mmc2"`）。 | `sdhci` `[out]`：填充控制器、时钟、引脚、位宽与卡类型（`MMC_TYPE_SD` 或 `MMC_TYPE_EMMC`）。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int sunxi_sdhci_init(sunxi_sdhci_t *sdhci)` | `sdhci` `[in,out]`：已填充的 SDHCI 实例。 | 成功返回 `0`，失败返回 `-1`。使能时钟与引脚、配置 I/O 电压并初始化控制器能力。 |
| `int sdmmc_init(sdmmc_pdata_t *data, sunxi_sdhci_t *hci)` | `hci` `[in]`：已初始化的 `sunxi_sdhci_t *`。 | `data` `[out]`：绑定 `data->hci = hci`，完成卡枚举并置位 `data->online`。成功返回 `0`，失败返回 `-1`。 |
| `uint32_t sdmmc_blk_read(sdmmc_pdata_t *data, uint8_t *buf, uint32_t blkno, uint32_t blkcnt)` | `data` `[in]`：已初始化卡实例；`blkno` `[in]`：起始 512 字节扇区号；`blkcnt` `[in]`：扇区数。 | `buf` `[out]`：读回数据（`blkcnt * 512` 字节）。返回实际读取块数（成功等于 `blkcnt`，失败返回 `0`）。 |
| `uint32_t sdmmc_blk_write(sdmmc_pdata_t *data, uint8_t *buf, uint32_t blkno, uint32_t blkcnt)` | `data` `[in]`；`buf` `[in]`：待写入数据；`blkno` `[in]`：起始扇区号；`blkcnt` `[in]`：扇区数。 | 返回实际写入块数（成功等于 `blkcnt`，失败返回 `0`）。 |
| `int sunxi_mmc_init(void *sdhci_hdl)` | `sdhci_hdl` `[in,out]`：`sunxi_sdhci_t *`。 | 成功返回 `0`，失败返回负值（`NO_CARD_ERR` / `UNUSABLE_ERR` / `TIMEOUT`）。 |
| `uint32_t sunxi_mmc_blk_read(void *sdhci, void *dst, uint32_t start, uint32_t blkcnt)` | 直接基于 `sunxi_sdhci_t *` 的底层块读接口。 | `dst` `[out]`：读回数据。返回读出块数（失败返回 `0`）。 |
| `uint32_t sunxi_mmc_blk_write(void *sdhci, void *dst, uint32_t start, uint32_t blkcnt)` | 直接基于 `sunxi_sdhci_t *` 的底层块写接口（`dst` 为源缓冲区）。 | 返回写入块数（失败返回 `0`）。 |

### 底层 SDHCI 与采样调优接口（`sdhci.h` 与 `tuning.h`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_sdhci_core_init(sunxi_sdhci_t *sdhci)` | `sdhci` `[in,out]`：主机控制器。 | 成功返回 `0`，失败返回 `-1`。复位控制器核心与 eMMC 复位脚。 |
| `void sunxi_sdhci_set_ios(sunxi_sdhci_t *sdhci)` | `sdhci` `[in]`：应用 `sdhci->mmc.clock`、`bus_width`、`speed_mode`。 | 无。 |
| `int sunxi_sdhci_xfer(sunxi_sdhci_t *sdhci, mmc_cmd_t *cmd, mmc_data_t *data)` | `sdhci` `[in]`；`cmd` `[in,out]`：命令与参数（响应写入 `cmd->response`）；`data` `[in,out]`：可选数据传输（纯命令传 `NULL`）。 | 成功返回 `0`，失败返回 `-1`。 |
| `int sunxi_sdhci_xfer_timeout(sunxi_sdhci_t *sdhci, mmc_cmd_t *cmd, mmc_data_t *data, uint32_t timeout_us)` | 同 `sunxi_sdhci_xfer`，支持指定微秒级超时。 | 成功返回 `0`，超时或错误返回 `-1`。 |
| `int sunxi_sdhci_set_mclk(sunxi_sdhci_t *sdhci, uint32_t clk_hz)` / `uint32_t sunxi_sdhci_get_mclk(sunxi_sdhci_t *sdhci)` | `clk_hz` `[in]`：目标模块时钟（Hz）。 | 写函数返回 `0` / `-1`；读函数返回当前频率（Hz）。 |
| `int sunxi_sdhci_update_phase(sunxi_sdhci_t *sdhci)` / `sunxi_sdhci_set_io_voltage(...)` / `sunxi_sdhci_set_skew(...)` | 主机相位、I/O 电压与偏斜配置钩子。 | 成功返回 `0`，失败返回负值。 |
| `void sunxi_sdhci_dump_reg(sunxi_sdhci_t *sdhci)` | `sdhci` `[in]`。 | 无。打印寄存器转储用于排查故障。 |
| `sunxi_mmc_execute_tuning` / `sunxi_mmc_execute_hs400_command_tuning` / `sunxi_mmc_execute_hs400_tuning` / `sunxi_mmc_tuning_reset` | `sdhci` `[in,out]`（需启用 `CONFIG_DRIVER_MMC_TUNING=y`）。 | 成功返回 `0`，未找到有效采样窗口返回负值。 |

## 使用示例

```c
#include <drivers/mmc/sdcard.h>
#include <dt-compatible/mmc-dt.h>
#include <log.h>

int mmc_read_mbr_demo(void)
{
	static sunxi_sdhci_t sdhci0;
	static sdmmc_pdata_t card0;
	static uint8_t sector[512] __attribute__((aligned(64)));

	if (sunxi_sdhci_dt_read_alias(&sdhci0, "mmc0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	if (sunxi_sdhci_init(&sdhci0) != 0)
		return -1;
	if (sdmmc_init(&card0, &sdhci0) != 0)
		return -1;

	/* 读取第 0 扇区（MBR） */
	if (sdmmc_blk_read(&card0, sector, 0, 1) != 1) {
		pr_err("MMC: read sector 0 failed\n");
		return -1;
	}
	pr_info("MMC: MBR signature = %02x %02x\n", sector[510], sector[511]);
	return DRIVER_OK;
}
```
