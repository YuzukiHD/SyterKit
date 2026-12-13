---
title: I2C / TWI Bus
description: Two-Wire Interface (TWI/I2C) master controller state machine, DTS binding, and register read/write API
---

`drivers/i2c/i2c.c` implements the Two-Wire Interface (TWI) I2C master controller driver, used to communicate with AXP-series PMUs, OLED displays, sensors, and EEPROMs.

## I2C Transaction State Machine

```mermaid
flowchart LR
    START["Send START (0x08)"] --> ADDR["Send 7-bit Slave Addr + W (0x18)"]
    ADDR --> REG["Send Register Offset Byte (0x28)"]
    REG --> MODE{"Write or Read?"}
    MODE -- Write --> WDATA["Send Data Byte (0x28)"] --> STOP["Send STOP"]
    MODE -- Read --> RSTART["Send Repeated START (0x10)"] --> RADDR["Send Slave Addr + R (0x40)"] --> RDATA["Read Data & Send NACK (0x58)"] --> STOP
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/i2c/i2c.h>`, `<dt-compatible/i2c-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_I2C`
- **DTS Binding**: `dts/bindings/i2c/allwinner,sunxi-i2c.yaml` (`compatible = "allwinner,sunxi-i2c"`)
- **DT Reader**: `dts/include/dt-compatible/i2c-dt.h` (e.g. `sunxi_i2c_dt_read_alias(&i2c, "i2c0")`)

## Key Types & Constants

- Speed constants: `SUNXI_I2C_SPEED_100K` (`100000`), `SUNXI_I2C_SPEED_400K` (`400000`).
- `sunxi_i2c_t`: controller `base`, `id`, `speed`, `gpio` (`gpio_scl`, `gpio_sda`), `i2c_clk`, `status`.

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_i2c_dt_read_alias(sunxi_i2c_t *i2c, const char *alias)` | `alias` `[in]`: DTS alias (e.g. `"i2c0"`, `"r_i2c0"`). | `i2c` `[out]`: populated I2C controller configuration. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `void sunxi_i2c_init(sunxi_i2c_t *i2c_dev)` | `i2c_dev` `[in,out]`: I2C descriptor. | None. Configures pins, bus clock, SCL frequency divider, soft-resets TWI, sets `i2c_dev->status = true`. |
| `int sunxi_i2c_write(sunxi_i2c_t *i2c_dev, uint8_t addr, uint32_t reg, uint8_t data)` | `i2c_dev` `[in]`: initialized bus; `addr` `[in]`: 7-bit slave address; `reg` `[in]`: register address; `data` `[in]`: byte to write. | `0` on success; negative status code on NACK, timeout, or bus error. |
| `int sunxi_i2c_read(sunxi_i2c_t *i2c_dev, uint8_t addr, uint32_t reg, uint8_t *data)` | `i2c_dev` `[in]`: initialized bus; `addr` `[in]`: 7-bit slave address; `reg` `[in]`: register address. | `data` `[out]`: received byte. Returns `0` on success, negative on error. |

## Usage Example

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

	/* Read register 0x0F from 7-bit slave 0x68 */
	if (sunxi_i2c_read(&i2c0, 0x68, 0x0F, &whoami) != 0) {
		pr_err("I2C: read failed\n");
		return -1;
	}
	pr_info("I2C: WHO_AM_I = 0x%02x\n", whoami);

	/* Write 0x01 to control register 0x10 */
	return sunxi_i2c_write(&i2c0, 0x68, 0x10, 0x01);
}
```
