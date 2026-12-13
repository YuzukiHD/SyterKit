---
title: UFS / SCSI 高速存储驱动
description: UFS 三层存储协议栈：UFSHC/UIC 链路建链、SCSI 命令集、块设备读写 API 与使用示例
---

`drivers/ufs/` 面向带 UFS 接口的 SoC（如 `sun60iw2` / A733）提供裸机 **UFS（Universal Flash Storage）** 存储协议栈，按三层划分：顶层块设备封装（`ufs.c`）、SCSI 命令层（`scsi.c`）以及 UFSHC 主机控制器与 UniPro / M-PHY 层（`ufshc.c` + `host/sunxi.c`）。

## UFS 协议栈分层架构图

```mermaid
flowchart TB
    APP["引导应用 / FatFS / 块读写调用"] --> UFS["UFS 顶层块设备层 (drivers/ufs/ufs.c)<br/>ufs_init() / ufs_read() / ufs_write() / ufs_capacity()"]
    UFS --> SCSI["SCSI 协议层 (drivers/ufs/scsi.c)<br/>TEST UNIT READY / REQUEST SENSE / READ(10/16) / WRITE(10/16)"]
    SCSI --> HC["UFSHC 控制器层 (drivers/ufs/ufshc.c)<br/>UTRD / UCD / PRDT / UPIU / UIC DME 命令 / 电源模式切换"]
    HC --> HOST["平台适配层 (drivers/ufs/host/)<br/>sun60iw2 M-PHY 校准、参考时钟与复位"]
```

## UFS 建链与初始化流程

```mermaid
flowchart LR
    A["ufshc_init()<br/>HCE 复位 + M-PHY 校准"] --> B["DME_LINKSTARTUP<br/>建立 UniPro 物理链路"]
    B --> C["NOP OUT / Query Descriptor<br/>探测厂商 ID 与 LUN 几何信息"]
    C --> D["切换高速档位<br/>HS-Gear1/2/3/4 电源模式"]
    D --> E["ufs_scsi_init()<br/>TEST UNIT READY & READ CAPACITY"]
    E --> F["就绪: ufs_read / ufs_write / ufs_blk_read"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/ufs/ufs.h>`、`<drivers/ufs/scsi.h>`、`<drivers/ufs/ufshc.h>`、`<drivers/ufs/host/sunxi.h>`、`<dt-compatible/ufs-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_UFS`、`CONFIG_DRIVER_UFS_HOST_SUN60IW2`、`CONFIG_DRIVER_UFS_DEBUG`
- **DTS 绑定**：`dts/bindings/ufs/allwinner,sunxi-ufs.yaml`（`compatible = "allwinner,sunxi-ufs"`）
- **DT 读取器**：`dts/include/dt-compatible/ufs-dt.h`

## 错误码

定义于 `<drivers/ufs/ufshc.h>`：`UFSHC_ERR_INVALID`（`-1`）、`UFSHC_ERR_IO`（`-2`）、`UFSHC_ERR_TIMEOUT`（`-3`）。

## 接口说明

### 高层设备接口（`ufs.h`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_ufs_dt_read_alias(struct ufshc_config *config, const char *alias)` | `alias` `[in]`：如 `"ufs0"`。 | `config` `[out]`：填充主机基址与超时参数。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int ufs_init(struct ufs_device *device, const struct ufshc_config *config)` | `config` `[in]`：主机配置。 | `device` `[out]`：初始化 LUN 0 设备状态。成功返回 `0`，失败返回 `UFSHC_ERR_*`。 |
| `int ufs_init_lun(struct ufs_device *device, const struct ufshc_config *config, uint8_t lun)` | `config` `[in]`；`lun` `[in]`：逻辑单元号（`0..UFS_SCSI_MAX_LUN`）。 | `device` `[out]`：初始化指定 LUN。成功返回 `0`，失败返回 `UFSHC_ERR_*`。 |
| `void ufs_exit(struct ufs_device *device)` | `device` `[in,out]`。 | 无。停止 UFSHCI 并清理状态。 |
| `int ufs_read(struct ufs_device *device, uint64_t lba, uint32_t blocks, void *buffer)` | `device` `[in]`；`lba` `[in]`：起始逻辑块号；`blocks` `[in]`：块数。 | `buffer` `[out]`：读回数据（`blocks * ufs_block_size(device)` 字节）。成功返回 `0`，失败返回 `UFSHC_ERR_*`。 |
| `int ufs_write(struct ufs_device *device, uint64_t lba, uint32_t blocks, const void *buffer)` | `device` `[in]`；`lba` `[in]`；`blocks` `[in]`；`buffer` `[in]`：源数据。 | 成功返回 `0`，失败返回 `UFSHC_ERR_*`。 |
| `uint32_t ufs_blk_read(struct ufs_device *device, void *buffer, uint64_t lba, uint32_t blocks)` / `ufs_blk_write(...)` | 兼容 MMC 风格的块读写封装。 | 返回实际传输块数（失败返回 `0`）。 |
| `uint64_t ufs_capacity(const struct ufs_device *device)` / `uint32_t ufs_block_size(...)` / `uint16_t ufs_manufacturer_id(...)` | `device` `[in]`：已初始化 UFS 设备。 | 返回总块数 / 单块字节数（通常 4096） / JEDEC 厂商 ID。 |

### SCSI 与 UFSHCI 底层接口（`scsi.h`、`ufshc.h`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int ufs_scsi_init(struct ufs_scsi_device *dev, struct ufshc_host *host, uint8_t lun)` | `host` `[in]`、`lun` `[in]`。 | `dev` `[out]`：探测块几何参数与型号。返回 `0` 或 `UFSHC_ERR_*`。 |
| `int ufs_scsi_exec(struct ufs_scsi_device *dev, const uint8_t *cdb, uint8_t cdb_len, void *data, size_t data_len, bool write)` | 自定义 SCSI CDB 及可选数据缓冲区。 | `data` `[in,out]`，更新 `dev->last_status` 与 `last_sense`。返回 `0` 或 `UFSHC_ERR_*`。 |
| `int ufs_scsi_test_unit_ready(struct ufs_scsi_device *dev)` / `ufs_scsi_request_sense(...)` | `dev` `[in,out]`。 | 就绪或成功返回 `0`，否则返回 `UFSHC_ERR_*`。 |
| `int ufshc_init(struct ufshc_host *host, const struct ufshc_config *config)` / `ufshc_exit(...)` | `config` `[in]`。 | `host` `[out]`。返回 `0` 或 `UFSHC_ERR_*`。 |
| `int ufshc_dme_get` / `ufshc_dme_set` / `ufshc_dme_get_sel` / `ufshc_dme_set_sel` | `host`、`attribute`、可选 `selector`、`peer`（`true` 表示对端设备）。 | 读写 UniPro DME 属性。返回 `0` 或 `UFSHC_ERR_*`。 |
| `int ufshc_query_flag` / `ufshc_query_attribute` / `ufshc_query_descriptor` / `ufshc_nop` / `ufshc_task_request` | UFS Query UPIU / NOP / 任务管理参数。 | 填充输出的标志/属性/描述符缓冲。返回 `0` 或 `UFSHC_ERR_*`。 |
| `int ufshc_get_max_power_mode` / `ufshc_change_power_mode` | `host`、`struct ufshc_power_mode *mode`。 | 查询或切换 UniPro HS/PWM 档位与通道数。返回 `0` 或 `UFSHC_ERR_*`。 |

## 使用示例

```c
#include <drivers/ufs/ufs.h>
#include <dt-compatible/ufs-dt.h>
#include <log.h>
#include <malloc.h>
#include <string.h>

int ufs_read_lba0_demo(void)
{
	struct ufshc_config cfg;
	if (sunxi_ufs_dt_read_alias(&cfg, "ufs0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	/* 将 UFS 设备结构与 DMA 缓冲区分配在 DRAM 中 */
	struct ufs_device *ufs = malloc(sizeof(*ufs));
	if (!ufs)
		return -1;
	memset(ufs, 0, sizeof(*ufs));

	if (ufs_init(ufs, &cfg) != 0) {
		free(ufs);
		return -1;
	}

	uint32_t blksz = ufs_block_size(ufs);
	pr_info("UFS: mfr=0x%04x, blocks=%llu, blksz=%u\n",
		ufs_manufacturer_id(ufs), (unsigned long long)ufs_capacity(ufs), blksz);

	uint8_t *buf = malloc(blksz);
	if (buf && ufs_read(ufs, 0, 1, buf) == 0)
		pr_info("UFS: LBA0 first word = 0x%08x\n", *(uint32_t *)buf);

	free(buf);
	ufs_exit(ufs);
	free(ufs);
	return DRIVER_OK;
}
```
