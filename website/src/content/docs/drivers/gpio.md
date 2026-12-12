---
title: GPIO / Pinctrl 引脚驱动
description: 全志 PIO v1/v2/v2-pow/v3/v4 引脚复用、上下拉、驱动强度与耐压域控制架构及 API
---

`drivers/gpio/` 实现了全志多代引脚控制器（PIO / R_PIO）的统一抽象。针对全志不同世代芯片寄存器步进（stride）与电源耐压寄存器（`POW_MOD_SEL`）的差异，驱动按版本拆分为 `gpio-v1.c`、`gpio-v2.c`、`gpio-v2-pow.c`、`gpio-v3.c` 与 `gpio-v4.c`，在编译期由 Kconfig 选择。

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

## Kconfig 配置选项

- `CONFIG_DRIVER_GPIO_V1` / `CONFIG_DRIVER_GPIO_V2` / `CONFIG_DRIVER_GPIO_V2_POW` / `CONFIG_DRIVER_GPIO_V3` / `CONFIG_DRIVER_GPIO_V4`
- `CONFIG_DRIVER_GPIO_LOG_*`

## 核心 API 参考 (`include/drivers/gpio/gpio.h`)

| 函数签名 | 说明 |
| --- | --- |
| `void sunxi_gpio_init(const gpio_mux_t *gpio)` | 配置引脚复用功能（输入/输出/外设 Mux）、上下拉与驱动能力 |
| `void sunxi_gpio_set_value(const gpio_mux_t *gpio, int value)` | 设置输出引脚电平（`0` 低电平 / 非 `0` 高电平） |
| `int sunxi_gpio_read(const gpio_mux_t *gpio)` | 读取引脚当前输入电平状态（`0` 或 `1`） |
| `void sunxi_gpio_set_pull(const gpio_mux_t *gpio, enum gpio_pull_t pull)` | 设置内部上拉、下拉或浮空 |
| `void sunxi_gpio_set_drv(const gpio_mux_t *gpio, gpio_drv_t drv)` | 设置引脚驱动电流强度等级 |
| `int sunxi_gpio_get_io_voltage(const gpio_mux_t *gpio)` | 读取引脚所属 Bank 的 IO 电压域（1.8V / 3.3V） |
| `int sunxi_gpio_set_io_voltage(const gpio_mux_t *gpio, uint32_t voltage_uv)` | 配置引脚所属 Bank 的 IO 耐压域（微伏） |
