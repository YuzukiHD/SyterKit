---
title: PWM Controller
description: Multi-channel PWM controller clock division, period/duty/polarity configuration, and channel control API
---

`drivers/pwm/pwm.c` implements the multi-channel PWM controller driver with independent nanosecond period and duty-cycle configuration, polarity inversion, cycle/pulse output modes, and per-channel enable/release control. It is used for LCD backlight dimming (via `drivers/display/backlight`) as well as fan, buzzer, and motor control.

## Channel Configuration Flow

```mermaid
flowchart LR
    DT["pwm-dt.h loads sunxi_pwm_t<br/>allwinner,sunxi-pwm"] --> INIT["sunxi_pwm_init(&pwm)<br/>Enable clocks/reset and init controller"]
    INIT --> CFG["sunxi_pwm_set_config(&pwm, ch, &cfg)<br/>Compute prescaler & period/duty regs, start output"]
    CFG --> REL["sunxi_pwm_release(&pwm, ch)<br/>Stop and release channel output"]
    REL --> DEINIT["sunxi_pwm_deinit(&pwm)<br/>Disable controller"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/pwm/pwm.h>`, `<dt-compatible/pwm-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_PWM`
- **DTS Binding**: `dts/bindings/pwm/allwinner,sunxi-pwm.yaml` (`compatible = "allwinner,sunxi-pwm"`)
- **DT Reader**: `dts/include/dt-compatible/pwm-dt.h`

## Key Types

```c
typedef struct sunxi_pwm_config {
	uint32_t duty_ns;              /* Active duration in nanoseconds */
	uint32_t period_ns;            /* Total period in nanoseconds */
	sunxi_pwm_polarity_t polarity; /* PWM_POLARITY_INVERSED (0) or PWM_POLARITY_NORMAL (1) */
	sunxi_pwm_mode_t pwm_mode;     /* PWM_MODE_CYCLE (0) or PWM_MODE_PLUSE (1) */
	uint32_t pluse_count;          /* Pulse count when pwm_mode == PWM_MODE_PLUSE */
} sunxi_pwm_config_t;
```

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_pwm_dt_read_alias(sunxi_pwm_t *pwm, const char *alias)` | `alias` `[in]`: DTS alias (e.g. `"pwm0"`). | `pwm` `[out]`: populated controller & channel map. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `void sunxi_pwm_init(sunxi_pwm_t *pwm)` | `pwm` `[in,out]`: PWM descriptor. | None. Enables PWM bus clock and marks `pwm->status = true`. |
| `void sunxi_pwm_deinit(sunxi_pwm_t *pwm)` | `pwm` `[in,out]`: initialized PWM descriptor. | None. Disables clocks, resets channel GPIOs, marks `pwm->status = false`. |
| `int sunxi_pwm_set_config(sunxi_pwm_t *pwm, int channel, sunxi_pwm_config_t *config)` | `pwm` `[in]`: initialized instance; `channel` `[in]`: 0-based channel (`0..15`); `config` `[in]`: timing/polarity/mode. | `0` on success; `-1` if uninitialized or invalid channel/config. |
| `int sunxi_pwm_release(sunxi_pwm_t *pwm, int channel)` | `pwm` `[in]`: initialized instance; `channel` `[in]`: channel index. | `0` on success; `-1` on invalid state or channel. |

## Usage Example

```c
#include <drivers/pwm/pwm.h>
#include <dt-compatible/pwm-dt.h>

int pwm_backlight_demo(void)
{
	static sunxi_pwm_t pwm;
	if (sunxi_pwm_dt_read_alias(&pwm, "pwm0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	sunxi_pwm_init(&pwm);

	/* 1 kHz (1,000,000 ns period), 40% duty cycle, normal polarity */
	sunxi_pwm_config_t cfg = {
		.duty_ns     = 400000,
		.period_ns   = 1000000,
		.polarity    = PWM_POLARITY_NORMAL,
		.pwm_mode    = PWM_MODE_CYCLE,
		.pluse_count = 0,
	};
	if (sunxi_pwm_set_config(&pwm, 2, &cfg) != 0)
		return -1;

	/* Later, release channel 2 when turning off */
	/* sunxi_pwm_release(&pwm, 2); */
	return DRIVER_OK;
}
```
