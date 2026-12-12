---
title: SID 安全 ID / eFuse 驱动
description: 全志 Security ID (SID) 芯片唯一序列号、芯片封装 MarkID 与一次性可编程 eFuse 读写 API
---

`drivers/sid/` 实现了全志 Security ID（SID / eFuse）控制器驱动，涵盖 18+ 款全志芯片的平台偏移适配（`drivers/sid/platform/sid-sun*.c`），用于读取芯片唯一 ChipID、芯片版本/子型号（Bonding/MarkID）、热敏校准值以及安全启动相关 eFuse 区域。

## 架构图

```mermaid
flowchart LR
    APP["应用 (read_chipsid / read_chip_efuse / DRAM校准)"] --> CORE["drivers/sid/sid.c<br/>sunxi_efuse_read / sram_read / write / dump"]
    CORE --> PLAT["drivers/sid/platform/sid-platform.c<br/>+ 对应 SoC sid-sun*.c"]
    PLAT --> HW["SID SRAM 镜像区 (只读高速) &<br/>SID 控制寄存器 (PRCTL / RDKEY)"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_SID`
- **DTS 绑定**：`dts/bindings/soc/allwinner,sunxi-sid.yaml`（`compatible = "allwinner,sunxi-sid"`）
- **DT 读取器**：`dts/include/dt-compatible/sid-dt.h`

## 核心 API 参考 (`include/drivers/sid/sid.h`)

| 函数签名 | 说明 |
| --- | --- |
| `uint32_t sunxi_efuse_sram_read(const sunxi_sid_t *sid, uint32_t offset)` | 直接从 SID 内部 SRAM 镜像区高速读取 32 位 eFuse 值 |
| `uint32_t sunxi_efuse_read(const sunxi_sid_t *sid, uint32_t offset)` | 通过硬件读命令序列（PRCTL）直接从物理 eFuse 单元读取 32 位值 |
| `int sunxi_efuse_write(const sunxi_sid_t *sid, uint32_t offset, uint32_t value)` | **不可逆烧录操作**：向指定偏移 eFuse 写入熔丝位 |
| `void sunxi_efuse_dump(const sunxi_sid_t *sid)` | 以十六进制转储芯片 SID/eFuse 区域内容 |
