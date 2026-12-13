---
title: DRAM 内存控制器驱动
description: DDR2/DDR3/LPDDR4/LPDDR5 控制器初始化、32 字参数表、设备树绑定与 API 参考
---

`drivers/dram/` 负责外部 DRAM 控制器与 PHY 初始化，涵盖 ZQ 阻抗校准、读写训练和自动容量探测，用于 Boot0 / SPL 及 eFEX 固件启动流程。

## 驱动架构与 SoC 实现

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

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/dram/dram.h>`、`<dt-compatible/dram-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_DRAM`
- **DTS 绑定**：`dts/bindings/memory/allwinner,sunxi-dram.yaml`（`compatible = "allwinner,sunxi-dram"`），核心属性 `allwinner,dram-parameters` 为固定 32 个 `uint32_t`，由具体 SoC 驱动解析，也可通过 [eFEX 运行时参数区](/zh-cn/architecture/efex-param/)覆盖。
- **DT 读取器**：`dts/include/dt-compatible/dram-dt.h`

## 关键类型

`sunxi_dram_t` 包含以下字段：

- `parameters[SUNXI_DRAM_MAX_PARAM_WORDS]` 与 `parameter_count`：由 `sunxi_dram_dt_read_alias()` 从设备树 `allwinner,dram-parameters` 读入。
- `memory_base` / `memory_size`：CPU 可见的 DRAM 地址窗口。
- `power`（`sunxi_dram_power_t`）：可选 [PMU](/zh-cn/drivers/pmu/) 句柄（`power.vdd_sys`、`power.ddr`）；设备树不解析 PMU 指针，由应用在调用 `sunxi_dram_init()` 前手动赋值。
- `size`：训练完成后写入的实测容量。

## 接口说明

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_dram_dt_read_alias(sunxi_dram_t *dram, const char *alias)` | `alias` `[in]`：设备树别名（如 `"dram0"`）。 | `dram` `[out]`：填充 DRAM 参数数组、寄存器窗口与基址。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `uint32_t sunxi_dram_init(sunxi_dram_t *dram)` | `dram` `[in,out]`：含参数（及可选 `dram->power.*`）的 DRAM 描述符。 | 执行 DRAM 初始化与训练，更新 `dram->size` 与训练后参数。成功返回检出容量（单位 **MB**，非零），失败返回 `0`。 |
| `uint32_t sunxi_get_dram_size(const sunxi_dram_t *dram)` | `dram` `[in]`：已初始化的 DRAM 实例。 | 返回检出容量（单位 **MB**；字节窗口见 `dram->memory_size`）。 |

## 使用示例

```c
#include <drivers/dram/dram.h>
#include <dt-compatible/dram-dt.h>
#include <log.h>
#include <malloc.h>

int board_dram_setup(axp_pmu_t *ddr_pmu)
{
	static sunxi_dram_t dram;

	if (sunxi_dram_dt_read_alias(&dram, "dram0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	/* 若目标平台需要 DRAM 供电调节，先绑定 PMU 句柄 */
	dram.power.ddr = ddr_pmu;

	uint32_t size_mb = sunxi_dram_init(&dram);
	if (size_mb == 0U) {
		pr_err("DRAM: training failed\n");
		return -1;
	}

	pr_info("DRAM: %u MB ready at 0x%lx\n", size_mb, (unsigned long)dram.memory_base);
	if (!dram.memory_size)
		dram.memory_size = (size_t)size_mb * 1024U * 1024U;
	return malloc_init(dram.memory_base, dram.memory_size);
}
```
