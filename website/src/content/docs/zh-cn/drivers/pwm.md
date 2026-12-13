---
title: PWM 脉宽调制驱动
description: 多通道 PWM 控制器时钟源分频、占空比/周期/极性配置与通道控制 API
---

`drivers/pwm/pwm.c` 实现了多通道 PWM 控制器驱动，支持纳秒级独立周期与占空比配置、极性翻转、周期/脉冲模式以及单通道启停，常用于 LCD 背光调光（对接 `drivers/display/backlight`）和风扇、蜂鸣器、电机控制。

## 通道配置流程

```mermaid
flowchart LR
    DT["pwm-dt.h 读取 sunxi_pwm_t<br/>allwinner,sunxi-pwm"] --> INIT["sunxi_pwm_init(&pwm)<br/>使能时钟/复位并初始化通道"]
    INIT --> CFG["sunxi_pwm_set_config(&pwm, ch, &cfg)<br/>计算预分频与 period/duty 寄存器并输出波形"]
    CFG --> REL["sunxi_pwm_release(&pwm, ch)<br/>关闭指定通道输出"]
    REL --> DEINIT["sunxi_pwm_deinit(&pwm)<br/>关闭控制器"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/pwm/pwm.h>`、`<dt-compatible/pwm-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_PWM`
- **DTS 绑定**：`dts/bindings/pwm/allwinner,sunxi-pwm.yaml`（`compatible = "allwinner,sunxi-pwm"`）
- **DT 读取器**：`dts/include/dt-compatible/pwm-dt.h`

## 关键类型

```c
typedef struct sunxi_pwm_config {
	uint32_t duty_ns;              /* 有效电平持续时间（纳秒） */
	uint32_t period_ns;            /* 总周期（纳秒） */
	sunxi_pwm_polarity_t polarity; /* PWM_POLARITY_INVERSED (0) 或 PWM_POLARITY_NORMAL (1) */
	sunxi_pwm_mode_t pwm_mode;     /* PWM_MODE_CYCLE (0) 或 PWM_MODE_PLUSE (1) */
	uint32_t pluse_count;          /* 脉冲模式下的脉冲个数 */
} sunxi_pwm_config_t;
```

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_pwm_dt_read_alias(sunxi_pwm_t *pwm, const char *alias)` | `alias` `[in]`：设备树别名（如 `"pwm0"`）。 | `pwm` `[out]`：填充控制器与通道引脚映射。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `void sunxi_pwm_init(sunxi_pwm_t *pwm)` | `pwm` `[in,out]`：PWM 描述符。 | 无。使能总线时钟并将 `pwm->status` 置为 `true`。 |
| `void sunxi_pwm_deinit(sunxi_pwm_t *pwm)` | `pwm` `[in,out]`：已初始化的 PWM 描述符。 | 无。关闭时钟、复位通道引脚并将 `pwm->status` 置为 `false`。 |
| `int sunxi_pwm_set_config(sunxi_pwm_t *pwm, int channel, sunxi_pwm_config_t *config)` | `pwm` `[in]`：已初始化实例；`channel` `[in]`：从 0 开始的通道号（`0..15`）；`config` `[in]`：周期/占空比/极性/模式。 | 成功返回 `0`；未初始化或参数非法返回 `-1`。 |
| `int sunxi_pwm_release(sunxi_pwm_t *pwm, int channel)` | `pwm` `[in]`：已初始化实例；`channel` `[in]`：通道号。 | 成功返回 `0`；状态或通道非法返回 `-1`。 |

## 使用示例

```c
#include <drivers/pwm/pwm.h>
#include <dt-compatible/pwm-dt.h>

int pwm_backlight_demo(void)
{
	static sunxi_pwm_t pwm;
	if (sunxi_pwm_dt_read_alias(&pwm, "pwm0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	sunxi_pwm_init(&pwm);

	/* 1 kHz（周期 1,000,000 ns），40% 占空比，正向极性 */
	sunxi_pwm_config_t cfg = {
		.duty_ns     = 400000,
		.period_ns   = 1000000,
		.polarity    = PWM_POLARITY_NORMAL,
		.pwm_mode    = PWM_MODE_CYCLE,
		.pluse_count = 0,
	};
	if (sunxi_pwm_set_config(&pwm, 2, &cfg) != 0)
		return -1;

	/* 关闭输出时可调用 sunxi_pwm_release(&pwm, 2); */
	return DRIVER_OK;
}
```
