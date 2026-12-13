---
title: PSRAM 伪静态内存驱动
description: 合封或外置 SQPI / OPI PSRAM 控制器初始化、校准、容量探测与 API 参考
---

`drivers/psram/` 面向集成片上合封（SIP）或外置 PSRAM 的 SoC（如 `sun252iw1` / V861、`sun252iw2` / F101），负责 SQPI / OPI PSRAM 控制器与 PHY 初始化、读写训练和容量探测。

## 架构与初始化流程

```mermaid
flowchart LR
    DTS["board.dts<br/>allwinner,sun252iw1-sqpi-psram<br/>allwinner,sunxi-psram"] --> DTR["psram-dt.h / psram-sqpi-dt.h"]
    DTR --> CORE["drivers/psram/psram.c<br/>sunxi_psram_init()"]
    CORE --> SOC["SoC 实现<br/>psram-sun252iw1.c / psram-sun252iw2.c"]
    SOC --> RET["返回有效 PSRAM 容量 (MB)"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/psram/psram.h>`、`<dt-compatible/psram-dt.h>`（SQPI PSRAM 使用 `<dt-compatible/psram-sqpi-dt.h>`）
- **Kconfig**：`CONFIG_DRIVER_PSRAM`
- **DTS 绑定**：`dts/bindings/memory/allwinner,sun252iw1-sqpi-psram.yaml`（`allwinner,sun252iw1-sqpi-psram`、`allwinner,sunxi-psram`）
- **DT 读取器**：`dts/include/dt-compatible/psram-dt.h`、`dts/include/dt-compatible/psram-sqpi-dt.h`

## 接口说明

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_psram_dt_read_alias(sunxi_psram_t *psram, const char *alias)` | `alias` `[in]`：如 `"psram0"`。 | `psram` `[out]`：填充参数与 CPU 地址窗口（`memory_base`、`memory_size`）。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int sunxi_sqpi_psram_dt_read_alias(sunxi_psram_t *psram, const char *alias)` | `alias` `[in]`：SQPI PSRAM 节点别名。 | `psram` `[out]`：填充 SQPI PSRAM 描述符。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `uint32_t sunxi_psram_init(sunxi_psram_t *psram)` | `psram` `[in,out]`：含参数的 PSRAM 实例。 | 初始化内置/外置 PSRAM 并更新 `psram->size`。成功返回检出容量（单位 **MB**），失败返回 `0`。 |
| `uint32_t sunxi_get_psram_size(const sunxi_psram_t *psram)` | `psram` `[in]`：已初始化的 PSRAM 实例。 | 返回检出容量（单位 **MB**）。 |

## 使用示例

```c
#include <drivers/psram/psram.h>
#include <dt-compatible/psram-dt.h>
#include <log.h>

int board_psram_setup(void)
{
	static sunxi_psram_t psram;

	if (sunxi_psram_dt_read_alias(&psram, "psram0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	uint32_t size_mb = sunxi_psram_init(&psram);
	if (size_mb == 0U) {
		pr_err("PSRAM: init failed\n");
		return -1;
	}
	pr_info("PSRAM: %u MB at 0x%lx\n", size_mb, (unsigned long)psram.memory_base);
	return DRIVER_OK;
}
```
