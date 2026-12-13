---
title: PMU 电源管理驱动 (AXP 系列)
description: X-Powers AXP1530 / AXP2101 / AXP2202 / AXP333 / AXP8191 电源管理芯片架构、分段调压查表与 API 参考
---

`drivers/pmu/` 支持 5 款 X-Powers AXP 电源管理芯片（PMIC）：**AXP1530**、**AXP2101**、**AXP2202**、**AXP333** 和 **AXP8191**。按照 SyterKit 的[显式驱动模型](/zh-cn/architecture/driver-model/)，PMU 在应用代码中手动绑定到具体的 [I2C 总线](/zh-cn/drivers/i2c/)，不通过设备树 compatible 自动匹配。应用先初始化 I2C 控制器，绑定芯片对应的 `axp_pmu_t` 实例并完成初始化，再按电源轨名称配置 DCDC / LDO 输出电压。

## 驱动架构图

```mermaid
flowchart TB
    APP["应用层 (main.c)<br/>显式选择板卡 PMIC 型号"] --> CHIP["芯片专有驱动 (DEFINE_AXP_PMU)"]
    CHIP --> C1["axp1530.c (支持双相模式)"]
    CHIP --> C2["axp2101.c"]
    CHIP --> C3["axp2202.c"]
    CHIP --> C4["axp333.c"]
    CHIP --> C5["axp8191.c"]
    C1 & C2 & C3 & C4 & C5 --> CORE["通用步进调压引擎<br/>drivers/pmu/axp.c (axp_set_vol / axp_get_vol)"]
    CORE --> I2C["drivers/i2c (sunxi_i2c_read / write)"]
```

## 调压流程

```mermaid
flowchart LR
    A["sunxi_i2c_init(&i2c)"] --> B["pmu_axpXXXX_config(&pmu, &i2c)<br/>绑定 I2C 控制器与芯片地址"]
    B --> C["pmu_axpXXXX_init(&pmu)<br/>读取 Chip ID 校验并初始化默认状态"]
    C --> D["pmu_axpXXXX_set_vol(&pmu, 'dcdc1', 1100, 1)<br/>查表计算分段步进寄存器值并使能输出"]
    D --> E["pmu_axpXXXX_get_vol(&pmu, 'dcdc1')<br/>回读确认设定电压 (mV)"]
```

## 头文件与 Kconfig

- **头文件**：`<drivers/pmu/axp.h>`
- **Kconfig**：`CONFIG_DRIVER_PMIC_AXP` 及对应芯片选项
- **DTS 绑定**：无。在板级或应用代码中直接绑定到已初始化的 `sunxi_i2c_t` 实例。

支持的芯片型号（`DEFINE_AXP_PMU(<chip>)`）：`axp1530`、`axp2101`、`axp2202`、`axp333`、`axp8191`。

## 接口说明

将下表 `<chip>` 替换为 `axp1530`、`axp2101`、`axp2202`、`axp333` 或 `axp8191`：

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int pmu_<chip>_config(axp_pmu_t *pmu, sunxi_i2c_t *i2c)` | `i2c` `[in]`：PMIC 所在 I2C 控制器实例。 | `pmu` `[out]`：填入芯片类型与 I2C 地址。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int pmu_<chip>_init(axp_pmu_t *pmu)` | `pmu` `[in,out]`：已配置的 PMU 句柄（调用前须先初始化对应 I2C 总线）。 | 成功返回 `0`（通过 I2C 探测芯片 ID 并初始化 PMIC）；总线不通或 ID 不匹配返回负值。 |
| `int pmu_<chip>_set_vol(axp_pmu_t *pmu, char *name, int set_vol, int onoff)` | `pmu` `[in]`；`name` `[in]`：电源轨名称（如 `"dcdc1"`、`"dcdc2"`、`"aldo1"`、`"bldo1"`）；`set_vol` `[in]`：目标电压（单位 **mV**，传 `0` 保持电压不变）；`onoff` `[in]`：`1` 开启、`0` 关闭、`-1` 保持开关状态不变。 | 成功返回 `0`；名称未知、电压超范围或 I2C 通信失败返回负值。 |
| `int pmu_<chip>_get_vol(axp_pmu_t *pmu, char *name)` | `pmu` `[in]`；`name` `[in]`：电源轨名称。 | 返回当前电压值（单位 **mV**，非负），失败返回负值。 |
| `void pmu_<chip>_dump(axp_pmu_t *pmu)` | `pmu` `[in]`。 | 无。通过 `printk` 打印全部电源轨电压与开关状态。 |
| `int pmu_axp1530_set_dual_phase(axp_pmu_t *pmu)` | `pmu` `[in]`：已初始化的 AXP1530 实例。 | 成功返回 `0`，失败返回 `-1`。启用 AXP1530 双相 DCDC 模式。 |
| `int axp_set_vol(axp_pmu_t *pmu, char *name, int set_vol, int onoff, axp_contrl_info *tbl, uint8_t tbl_size)` | 各 PMIC 驱动内部复用的通用查表设压函数。 | 成功返回 `0`，失败返回负值。 |
| `int axp_get_vol(axp_pmu_t *pmu, char *name, axp_contrl_info *tbl, uint8_t tbl_size)` | 通用查表读压函数。 | 返回电压值（mV），失败返回负值。 |
| `bool axp_pmu_matches(const axp_pmu_t *pmu, axp_pmu_type_t type)` | `pmu` `[in]`：PMU 句柄；`type` `[in]`：期望的 `axp_pmu_type_t` 枚举值。 | 句柄已配置有效 I2C 总线与地址且型号匹配时返回 `true`，否则返回 `false`。 |

## 使用示例

```c
#include <drivers/i2c/i2c.h>
#include <drivers/pmu/axp.h>
#include <dt-compatible/i2c-dt.h>
#include <log.h>

int board_pmu_setup(axp_pmu_t *pmu)
{
	static sunxi_i2c_t r_i2c0;

	if (sunxi_i2c_dt_read_alias(&r_i2c0, "r_i2c0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	if (pmu_axp2202_config(pmu, &r_i2c0) != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	sunxi_i2c_init(&r_i2c0);
	if (pmu_axp2202_init(pmu) != 0) {
		pr_err("PMU: AXP2202 init failed\n");
		return -1;
	}

	/* 将 dcdc1 设为 1100 mV 并使能输出 */
	if (pmu_axp2202_set_vol(pmu, "dcdc1", 1100, 1) != 0)
		return -1;

	int mv = pmu_axp2202_get_vol(pmu, "dcdc1");
	pr_info("PMU: dcdc1 = %d mV\n", mv);
	pmu_axp2202_dump(pmu);
	return DRIVER_OK;
}
```
