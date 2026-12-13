---
title: GPIO / Pinctrl 引脚驱动
description: PIO v1/v2/v2-pow/v3/v4 引脚复用、上下拉、驱动强度与耐压域控制架构及 API
---

`drivers/gpio/` 对多代 PIO / R_PIO 引脚控制器提供统一抽象。不同世代芯片的寄存器步进（stride）与电源耐压寄存器（`POW_MOD_SEL`）布局存在差异，驱动据此拆分为 `gpio-v1.c`、`gpio-v2.c`、`gpio-v2-pow.c`、`gpio-v3.c` 和 `gpio-v4.c`，编译期通过 Kconfig 选定其中之一。

## 版本架构图

```mermaid
flowchart LR
    API["统一引脚接口<br/>include/drivers/gpio/gpio.h"] --> V1["gpio-v1.c (经典 0x24 步进)"]
    API --> V2["gpio-v2.c (0x30 步进)"]
    API --> V2P["gpio-v2-pow.c (含 IO 电压域切换)"]
    API --> V3["gpio-v3.c (新一代 PIO 布局)"]
    API --> V4["gpio-v4.c (最新 SoC 布局)"]
    DT["pinctrl-dt.h / gpio-dt.h<br/>allwinner,sunxi-pinctrl"] --> API
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/gpio/gpio.h>`、`<dt-compatible/gpio-dt.h>`
- **Kconfig**：
  - 默认编译（`drivers/gpio/`），按硬件布局选择 `CONFIG_DRIVER_GPIO_V1`、`CONFIG_DRIVER_GPIO_V2`、`CONFIG_DRIVER_GPIO_V2_POW`（支持引脚组 I/O 电压读取与切换）、`CONFIG_DRIVER_GPIO_V3` 或 `CONFIG_DRIVER_GPIO_V4`。
  - `CONFIG_DRIVER_GPIO_LOG_*`：独立设置驱动日志级别。
- **DTS 绑定**：`compatible = "allwinner,sunxi-pinctrl"`（由 `dts/include/dt-compatible/gpio-dt.h` 与 `pinctrl-dt.h` 解析）。

## 关键类型与常量

- `GPIO_PIN(port, num)`：编码端口（`GPIO_PORTA`..`GPIO_PORTN`）与引脚号（`0..31`）。
- 复用功能：`GPIO_INPUT`（`0`）、`GPIO_OUTPUT`（`1`）、`GPIO_PERIPH_MUX2`..`GPIO_PERIPH_MUX8`、`GPIO_PERIPH_MUX14`、`GPIO_DISABLED`（`0xf`）。
- 电平常量：`GPIO_LEVEL_LOW`（`0`）、`GPIO_LEVEL_HIGH`（`1`）。
- 上下拉模式（`enum gpio_pull_t`）：`GPIO_PULL_UP`、`GPIO_PULL_DOWN`、`GPIO_PULL_NONE`。
- `gpio_mux_t`：`{ uintptr_t base; gpio_t pin; uint8_t bank; uint8_t mux; }`。

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_gpio_dt_read_alias(sunxi_gpio_t *gpio, const char *alias)` | `alias` `[in]`：设备树别名（如 `"pio"`）。 | `gpio` `[out]`：控制器基址与端口范围。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `bool sunxi_gpio_dt_read_property(gpio_mux_t *gpio, int node, const char *name)` | `node` `[in]`：设备树节点偏移；`name` `[in]`：4-cell GPIO 属性名（如 `"enable-gpios"`）。 | `gpio` `[out]`：填充后的引脚描述符。成功返回 `true`，失败返回 `false`。 |
| `void sunxi_gpio_init(const gpio_mux_t *gpio)` | `gpio` `[in]`：包含控制器基址、引脚号、端口索引及复用功能。 | 无。写入引脚复用寄存器。 |
| `void sunxi_gpio_set_value(const gpio_mux_t *gpio, int value)` | `gpio` `[in]`：已设为 `GPIO_OUTPUT` 的引脚；`value` `[in]`：`0`（`GPIO_LEVEL_LOW`）或 `1`（`GPIO_LEVEL_HIGH`）。 | 无。设置输出电平。 |
| `int sunxi_gpio_read(const gpio_mux_t *gpio)` | `gpio` `[in]`：引脚描述符。 | 返回 `0`（低电平）或 `1`（高电平）。 |
| `void sunxi_gpio_set_pull(const gpio_mux_t *gpio, enum gpio_pull_t pull)` | `gpio` `[in]`：引脚描述符；`pull` `[in]`：`GPIO_PULL_UP`、`GPIO_PULL_DOWN` 或 `GPIO_PULL_NONE`。 | 无。配置内部上下拉电阻。 |
| `void sunxi_gpio_set_drv(const gpio_mux_t *gpio, gpio_drv_t drv)` | `gpio` `[in]`：引脚描述符；`drv` `[in]`：驱动强度等级（`0..3`，依硬件而定）。 | 无。配置引脚驱动能力。 |
| `int sunxi_gpio_get_io_voltage(const gpio_mux_t *gpio)` *(需 `CONFIG_DRIVER_GPIO_V2_POW`)* | `gpio` `[in]`：目标端口组的任一引脚。 | 返回 `GPIO_IO_VOLTAGE_1V8`（`1800000`）或 `GPIO_IO_VOLTAGE_3V3`（`3300000`）；不支持时返回负值。 |
| `int sunxi_gpio_set_io_voltage(const gpio_mux_t *gpio, uint32_t voltage_uv)` *(需 `CONFIG_DRIVER_GPIO_V2_POW`)* | `gpio` `[in]`：目标端口组引脚；`voltage_uv` `[in]`：`GPIO_IO_VOLTAGE_1V8` 或 `GPIO_IO_VOLTAGE_3V3`。 | 成功返回 `0`；不支持该端口或电压时返回负值。 |

## 使用示例

```c
#include <drivers/gpio/gpio.h>
#include <dt-compatible/gpio-dt.h>
#include <log.h>

int led_and_button_demo(void)
{
	sunxi_gpio_t pio;
	if (sunxi_gpio_dt_read_alias(&pio, "pio") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	/* 配置 PC2 为推挽输出，驱动强度 2 */
	gpio_mux_t led = {
		.base = pio.base,
		.pin  = GPIO_PIN(GPIO_PORTC, 2),
		.bank = GPIO_PORTC - pio.bank_base,
		.mux  = GPIO_OUTPUT,
	};
	sunxi_gpio_init(&led);
	sunxi_gpio_set_drv(&led, 2);
	sunxi_gpio_set_value(&led, GPIO_LEVEL_HIGH);

	/* 配置 PC3 为上拉输入 */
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
