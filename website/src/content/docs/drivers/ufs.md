---
title: UFS / SCSI 高速存储驱动
description: 全志 UFS (Universal Flash Storage) 三层协议栈：UFSHC/UIC 链路建链、SCSI 命令集与块设备读写 API
---

`drivers/ufs/` 为高端全志 SoC（如 `sun60iw2` / A733）实现了完整的裸机 **UFS（Universal Flash Storage）** 存储协议栈，采用标准的三层架构：**顶层块设备封装（`ufs.c`）** → **SCSI 命令层（`scsi.c`）** → **UFSHC 主机控制器与 UniPro/M-PHY 层（`ufshc.c` + `host/sunxi.c`）**。

## UFS 协议栈分层架构图

```mermaid
flowchart TB
    APP["引导应用 / FatFS / 块读写调用"] --> UFS["UFS 顶层块设备层 (drivers/ufs/ufs.c)<br/>ufs_init() / ufs_read() / ufs_write() / ufs_capacity()"]
    UFS --> SCSI["SCSI 协议层 (drivers/ufs/scsi.c)<br/>TEST UNIT READY / REQUEST SENSE / READ(10/16) / WRITE(10/16)"]
    SCSI --> HC["UFSHC 控制器层 (drivers/ufs/ufshc.c)<br/>UTRD / UCD / PRDT / UPIU / UIC DME 命令 / 电源模式切换"]
    HC --> HOST["全志平台适配层 (drivers/ufs/host/)<br/>sun60iw2 M-PHY 校准、参考时钟与复位"]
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

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_UFS`、`CONFIG_DRIVER_UFS_HOST_SUN60IW2`、`CONFIG_DRIVER_UFS_DEBUG`
- **DTS 绑定**：`dts/bindings/ufs/allwinner,sunxi-ufs.yaml`（`compatible = "allwinner,sunxi-ufs"`）
- **DT 读取器**：`dts/include/dt-compatible/ufs-dt.h`

## 核心 API 参考 (`include/drivers/ufs/`)

| 函数签名 | 所在头文件 | 说明 |
| --- | --- | --- |
| `int ufs_init(struct ufs_device *device, const struct ufshc_config *config)` | `ufs.h` | 初始化 UFS 控制器、建链并挂载默认 LUN 0 |
| `int ufs_init_lun(struct ufs_device *device, const struct ufshc_config *config, uint8_t lun)` | `ufs.h` | 初始化并挂载指定逻辑单元号 `lun` |
| `void ufs_exit(struct ufs_device *device)` | `ufs.h` | 关闭 UFS 设备与主机控制器 |
| `int ufs_read / ufs_write(struct ufs_device *dev, uint64_t lba, uint32_t blocks, void *buf)` | `ufs.h` | 按 LBA 与块数执行高速读写 |
| `uint32_t ufs_blk_read / ufs_blk_write(...)` | `ufs.h` | 兼容 FatFS/块接口的读写封装（返回成功块数） |
| `uint64_t ufs_capacity(const struct ufs_device *dev)` / `uint32_t ufs_block_size(...)` / `uint16_t ufs_manufacturer_id(...)` | `ufs.h` | 查询 LUN 总容量、逻辑块大小（通常 4096B）与厂商 ID |
| `int ufs_scsi_exec(...)` / `ufs_scsi_test_unit_ready(...)` / `ufs_scsi_request_sense(...)` | `scsi.h` | 执行底层 SCSI CDB 命令 |
| `int ufshc_init(...)` / `ufshc_exec(...)` / `ufshc_uic_command(...)` | `ufshc.h` | 执行底层 UPIU 传输请求与 UniPro UIC DME 命令 |
