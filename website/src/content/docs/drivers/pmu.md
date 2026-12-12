---
title: PMU 电源管理驱动 (AXP 系列)
description: 全志 AXP1530 / AXP2101 / AXP2202 / AXP333 / AXP8191 电源芯片架构、电压查表机制与完整 API
---

`drivers/pmu/` 支持全志生态主流的 5 款 X-Powers AXP 电源管理芯片（PMIC）：**AXP1530**、**AXP2101**、**AXP2202**、**AXP333**、**AXP8191**。基于 SyterKit 的显式驱动哲学，应用层直接绑定已初始化的 I2C 控制器并调用真实芯片 API，确保在 DRAM 初始化前精准建立各路 DCDC / LDO 电源轨。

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
    D --> E["pmu_axpXXXX_get_vol(&pmu, 'dcdc1')<br/>回读确认实测设定电压 (mV)"]
```

## Kconfig 配置

- `CONFIG_DRIVER_PMIC_AXP`：启用 AXP PMIC 通用引擎与全部 AXP 芯片支持。

## 核心 API 参考 (`include/drivers/pmu/axp.h`)

宏 `DEFINE_AXP_PMU(chip)` 为每款芯片（`axp1530`、`axp2101`、`axp2202`、`axp333`、`axp8191`）生成一致的强类型接口族：

| 函数族 / 签名 | 说明 |
| --- | --- |
| `int pmu_<chip>_config(axp_pmu_t *pmu, sunxi_i2c_t *i2c)` | 绑定 I2C 总线与该芯片默认/备用 7 位从机地址 |
| `int pmu_<chip>_init(axp_pmu_t *pmu)` | 验证芯片 ID 并执行上电基础初始化 |
| `int pmu_<chip>_set_vol(axp_pmu_t *pmu, char *name, int set_vol, int onoff)` | 设置指定电源轨（如 `"dcdc1"`, `"aldo1"`, `"bldo2"`）的电压（mV）及开关状态 |
| `int pmu_<chip>_get_vol(axp_pmu_t *pmu, char *name)` | 读取指定电源轨当前配置的电压（mV） |
| `int pmu_<chip>_dump(axp_pmu_t *pmu)` | 打印该芯片所有电源轨当前电压与开关状态 |
| `int pmu_axp1530_set_dual_phase(axp_pmu_t *pmu)` | （AXP1530 专有）配置 DCDC 双相并联输出模式 |
| `int axp_set_vol(...)` / `int axp_get_vol(...)` | 底层通用分段步进（`axp_contrl_info`）查表读写引擎 |
| `bool axp_pmu_matches(const axp_pmu_t *pmu, axp_pmu_type_t type)` | 判断已初始化的 PMU 实例是否匹配指定型号枚举 |
