---
title: GPIO & Pinctrl
description: PIO v1/v2/v2-pow/v3/v4 pin multiplexing, pull bias, drive strength, and I/O voltage domain control API
---

`drivers/gpio/` provides a unified abstraction over multiple generations of PIO / R_PIO pin controllers. Because bank register strides and I/O voltage domain registers (`POW_MOD_SEL`) vary across SoC generations, the implementation is split into `gpio-v1.c`, `gpio-v2.c`, `gpio-v2-pow.c`, `gpio-v3.c`, and `gpio-v4.c`, selected at compile time through Kconfig.

## Architecture

```mermaid
flowchart LR
    API["Unified Pin API<br/>include/drivers/gpio/gpio.h"] --> V1["gpio-v1.c (0x24 bank stride)"]
    API --> V2["gpio-v2.c (0x30 bank stride)"]
    API --> V2P["gpio-v2-pow.c (with I/O voltage domain switch)"]
    API --> V3["gpio-v3.c (next-gen PIO layout)"]
    API --> V4["gpio-v4.c (latest SoC layout)"]
    DT["pinctrl-dt.h / gpio-dt.h<br/>allwinner,sunxi-pinctrl"] --> API
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/gpio/gpio.h>`, `<dt-compatible/gpio-dt.h>`
- **Kconfig**:
  - Always built (`drivers/gpio/`); select hardware layout via `CONFIG_DRIVER_GPIO_V1`, `CONFIG_DRIVER_GPIO_V2`, `CONFIG_DRIVER_GPIO_V2_POW` (adds bank I/O voltage detection/switching), `CONFIG_DRIVER_GPIO_V3`, or `CONFIG_DRIVER_GPIO_V4`.
  - `CONFIG_DRIVER_GPIO_LOG_*`: configures per-driver log verbosity.
- **DTS Binding**: `compatible = "allwinner,sunxi-pinctrl"` (read via `dts/include/dt-compatible/gpio-dt.h` and `pinctrl-dt.h`).

## Key Types & Constants

- `GPIO_PIN(port, num)`: encodes port (`GPIO_PORTA` .. `GPIO_PORTN`) and pin number (`0..31`).
- Mux modes: `GPIO_INPUT` (`0`), `GPIO_OUTPUT` (`1`), `GPIO_PERIPH_MUX2`..`GPIO_PERIPH_MUX8`, `GPIO_PERIPH_MUX14`, `GPIO_DISABLED` (`0xf`).
- Levels: `GPIO_LEVEL_LOW` (`0`), `GPIO_LEVEL_HIGH` (`1`).
- Pull modes (`enum gpio_pull_t`): `GPIO_PULL_UP`, `GPIO_PULL_DOWN`, `GPIO_PULL_NONE`.
- `gpio_mux_t`: `{ uintptr_t base; gpio_t pin; uint8_t bank; uint8_t mux; }`.

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_gpio_dt_read_alias(sunxi_gpio_t *gpio, const char *alias)` | `alias` `[in]`: DTS alias (e.g. `"pio"`). | `gpio` `[out]`: controller base & bank range. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `bool sunxi_gpio_dt_read_property(gpio_mux_t *gpio, int node, const char *name)` | `node` `[in]`: DT node offset; `name` `[in]`: 4-cell GPIO property (e.g. `"enable-gpios"`). | `gpio` `[out]`: populated pin descriptor. Returns `true` on success, `false` on error. |
| `void sunxi_gpio_init(const gpio_mux_t *gpio)` | `gpio` `[in]`: pin controller base, pin, bank, and mux function. | None. Programs pin mux register. |
| `void sunxi_gpio_set_value(const gpio_mux_t *gpio, int value)` | `gpio` `[in]`: pin configured as `GPIO_OUTPUT`; `value` `[in]`: `0` (`GPIO_LEVEL_LOW`) or `1` (`GPIO_LEVEL_HIGH`). | None. Drives output level. |
| `int sunxi_gpio_read(const gpio_mux_t *gpio)` | `gpio` `[in]`: pin descriptor. | `0` (low) or `1` (high). |
| `void sunxi_gpio_set_pull(const gpio_mux_t *gpio, enum gpio_pull_t pull)` | `gpio` `[in]`: pin descriptor; `pull` `[in]`: `GPIO_PULL_UP`, `GPIO_PULL_DOWN`, or `GPIO_PULL_NONE`. | None. Configures internal bias resistor. |
| `void sunxi_gpio_set_drv(const gpio_mux_t *gpio, gpio_drv_t drv)` | `gpio` `[in]`: pin descriptor; `drv` `[in]`: drive strength level (`0..3`, hardware dependent). | None. Programs pin drive strength. |
| `int sunxi_gpio_get_io_voltage(const gpio_mux_t *gpio)` *(with `CONFIG_DRIVER_GPIO_V2_POW`)* | `gpio` `[in]`: pin identifying the bank. | `GPIO_IO_VOLTAGE_1V8` (`1800000`) or `GPIO_IO_VOLTAGE_3V3` (`3300000`); negative if unsupported. |
| `int sunxi_gpio_set_io_voltage(const gpio_mux_t *gpio, uint32_t voltage_uv)` *(with `CONFIG_DRIVER_GPIO_V2_POW`)* | `gpio` `[in]`: pin identifying the bank; `voltage_uv` `[in]`: `GPIO_IO_VOLTAGE_1V8` or `GPIO_IO_VOLTAGE_3V3`. | `0` on success; negative on unsupported bank or voltage. |

## Usage Example

```c
#include <drivers/gpio/gpio.h>
#include <dt-compatible/gpio-dt.h>
#include <log.h>

int led_and_button_demo(void)
{
	sunxi_gpio_t pio;
	if (sunxi_gpio_dt_read_alias(&pio, "pio") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	/* Configure PC2 as output with drive strength 2 */
	gpio_mux_t led = {
		.base = pio.base,
		.pin  = GPIO_PIN(GPIO_PORTC, 2),
		.bank = GPIO_PORTC - pio.bank_base,
		.mux  = GPIO_OUTPUT,
	};
	sunxi_gpio_init(&led);
	sunxi_gpio_set_drv(&led, 2);
	sunxi_gpio_set_value(&led, GPIO_LEVEL_HIGH);

	/* Configure PC3 as input with pull-up */
	gpio_mux_t btn = {
		.base = pio.base,
		.pin  = GPIO_PIN(GPIO_PORTC, 3),
		.bank = GPIO_PORTC - pio.bank_base,
		.mux  = GPIO_INPUT,
	};
	sunxi_gpio_init(&btn);
	sunxi_gpio_set_pull(&btn, GPIO_PULL_UP);

	int state = sunxi_gpio_read(&btn);
	pr_info("Button PC3 state: %d\n", state);
	return DRIVER_OK;
}
```
