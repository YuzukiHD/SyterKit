---
title: I2C / TWI 总线驱动
description: Two-Wire Interface (TWI/I2C) 主机控制器状态机、DTS 绑定与读写 API
---

`drivers/i2c/i2c.c` 实现了 TWI（Two-Wire Interface）I2C 主机控制器驱动，用于访问 AXP 系列 PMU 电源芯片、OLED 屏幕、传感器与 EEPROM。

## I2C 传输状态机流程

```mermaid
flowchart LR
    START["发送 START (0x08)"] --> ADDR["发送 7-bit 从机地址+W (0x18)"]
    ADDR --> REG["发送寄存器偏移字节 (0x28)"]
    REG --> MODE{"写操作还是读操作?"}
    MODE -- 写 --> WDATA["发送数据字节 (0x28)"] --> STOP["发送 STOP"]
    MODE -- 读 --> RSTART["发送 Repeated START (0x10)"] --> RADDR["发送从机地址+R (0x40)"] --> RDATA["读取数据并发送 NACK (0x58)"] --> STOP
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/i2c/i2c.h>`、`<dt-compatible/i2c-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_I2C`
- **DTS 绑定**：`dts/bindings/i2c/allwinner,sunxi-i2c.yaml`（`compatible = "allwinner,sunxi-i2c"`）
- **DT 读取器**：`dts/include/dt-compatible/i2c-dt.h`（如 `sunxi_i2c_dt_read_alias(&i2c, "i2c0")`）

## 关键类型与常量

- 速率常量：`SUNXI_I2C_SPEED_100K`（`100000`）、`SUNXI_I2C_SPEED_400K`（`400000`）。
- `sunxi_i2c_t`：控制器 `base`、`id`、`speed`、`gpio`（`gpio_scl`、`gpio_sda`）、`i2c_clk`、`status`。

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_i2c_dt_read_alias(sunxi_i2c_t *i2c, const char *alias)` | `alias` `[in]`：设备树别名（如 `"i2c0"`、`"r_i2c0"`）。 | `i2c` `[out]`：填充 I2C 控制器配置。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `void sunxi_i2c_init(sunxi_i2c_t *i2c_dev)` | `i2c_dev` `[in,out]`：I2C 实例。 | 无。配置引脚、时钟、SCL 分频并软复位 TWI，完成后置 `i2c_dev->status = true`。 |
| `int sunxi_i2c_write(sunxi_i2c_t *i2c_dev, uint8_t addr, uint32_t reg, uint8_t data)` | `i2c_dev` `[in]`：已初始化总线；`addr` `[in]`：7 位从机地址；`reg` `[in]`：寄存器地址；`data` `[in]`：写入字节。 | 成功返回 `0`；NACK、超时或总线错误返回负值。 |
| `int sunxi_i2c_read(sunxi_i2c_t *i2c_dev, uint8_t addr, uint32_t reg, uint8_t *data)` | `i2c_dev` `[in]`：已初始化总线；`addr` `[in]`：7 位从机地址；`reg` `[in]`：寄存器地址。 | `data` `[out]`：读回的字节。成功返回 `0`，失败返回负值。 |

## 使用示例

```c
#include <drivers/i2c/i2c.h>
#include <dt-compatible/i2c-dt.h>
#include <log.h>

int i2c_sensor_demo(void)
{
	static sunxi_i2c_t i2c0;
	uint8_t whoami = 0;

	if (sunxi_i2c_dt_read_alias(&i2c0, "i2c0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	sunxi_i2c_init(&i2c0);

	/* 从 7 位从机地址 0x68 读取寄存器 0x0F */
	if (sunxi_i2c_read(&i2c0, 0x68, 0x0F, &whoami) != 0) {
		pr_err("I2C: read failed\n");
		return -1;
	}
	pr_info("I2C: WHO_AM_I = 0x%02x\n", whoami);

	/* 向控制寄存器 0x10 写入 0x01 */
	return sunxi_i2c_write(&i2c0, 0x68, 0x10, 0x01);
}
```
