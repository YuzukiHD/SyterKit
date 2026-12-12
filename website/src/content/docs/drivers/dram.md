---
title: DRAM 内存控制器驱动
description: 全志 13 款 SoC 的 DDR2/DDR3/LPDDR4/LPDDR5 控制器初始化、32 字参数表与 API 详解
---

`drivers/dram/` 负责全志全系列 SoC 的外部 DRAM 控制器与 PHY 初始化（包括阻抗校准 ZQ、读写训练、自动容量探测），是 Boot0 / SPL 与 eFEX 固件的核心环节。

## 驱动架构与 13 款 SoC 实现

```mermaid
flowchart TB
    DTS["board.dts: allwinner,sunxi-dram<br/>allwinner,dram-parameters (32 words)"] --> READER["dts/include/dt-compatible/dram-dt.h<br/>sunxi_dram_dt_read_alias()"]
    READER --> COMMON["drivers/dram/dram.c<br/>sunxi_dram_init() / sunxi_get_dram_size()"]
    COMMON --> SOC["编译期链接唯一 SoC DRAM 驱动"]
    SOC --> G1["sun8iw20 / sun8iw21 / sun8iw22"]
    SOC --> G2["sun20iw1 / sun252iw1 / sun300iw1"]
    SOC --> G3["sun50iw9 / sun50iw10"]
    SOC --> G4["sun55iw3 / sun55iw6 / sun60iw2 / sun65iw1"]
```

## 初始化流程

```mermaid
flowchart LR
    A["读取 32 字 dram_para<br/>(来自 DTS 或 eFEX 参数区)"] --> B["配置 DRAM PLL 与 MBUS 时钟"]
    B --> C["初始化 MCTL_COM / MCTL_CTL / MCTL_PHY"]
    C --> D["执行 ZQ 校准与 DQS Gate/Read/Write Training"]
    D --> E["自动探测物理容量 (MB) 并校验读写"]
    E --> F["返回有效 DRAM 大小 (MB)，失败返回 0"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_DRAM`
- **DTS 绑定**：`dts/bindings/memory/allwinner,sunxi-dram.yaml`（`compatible = "allwinner,sunxi-dram"`），核心属性为固定 32 个 `uint32_t` 的 `allwinner,dram-parameters`。各 SoC 驱动自行解释这 32 个字的含义。
- **DT 读取器**：`dts/include/dt-compatible/dram-dt.h`

## 核心 API 参考 (`include/drivers/dram/dram.h`)

| 函数签名 | 返回值 | 说明 |
| --- | --- | --- |
| `uint32_t sunxi_dram_init(sunxi_dram_t *dram)` | DRAM 容量（单位 MB），失败返回 `0` | 执行完整的 DRAM 控制器与 PHY 初始化及容量探测 |
| `uint32_t sunxi_get_dram_size(const sunxi_dram_t *dram)` | DRAM 容量（单位 MB） | 查询已初始化的 DRAM 总容量 |

## 使用示例

```c
#include <dt-compatible/dram-dt.h>
#include <drivers/dram/dram.h>

static sunxi_dram_t dram;
if (sunxi_dram_dt_read_alias(&dram, "dram0") == DRIVER_OK) {
    uint32_t size_mb = sunxi_dram_init(&dram);
    pr_info("DRAM initialized: %u MiB
", size_mb);
}
```
