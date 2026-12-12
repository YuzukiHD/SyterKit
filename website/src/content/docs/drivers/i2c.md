---
title: I2C / TWI 总线驱动
description: 全志 Two-Wire Interface (TWI/I2C) 主机控制器状态机、DTS 绑定与读写 API
---

`drivers/i2c/i2c.c` 实现了全志 TWI（Two-Wire Interface）I2C 主机控制器驱动，广泛用于访问 AXP 系列 PMU 电源芯片、OLED 屏幕、传感器与 EEPROM。

## I2C 传输状态机流程

```mermaid
flowchart LR
    START["发送 START (0x08)"] --> ADDR["发送 7-bit 从机地址+W (0x18)"]
    ADDR --> REG["发送寄存器偏移字节 (0x28)"]
    REG --> MODE{"写操作还是读操作?"}
    MODE -- 写 --> WDATA["发送数据字节 (0x28)"] --> STOP["发送 STOP"]
    MODE -- 读 --> RSTART["发送 Repeated START (0x10)"] --> RADDR["发送从机地址+R (0x40)"] --> RDATA["读取数据并发送 NACK (0x58)"] --> STOP
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_I2C`
- **DTS 绑定**：`dts/bindings/i2c/allwinner,sunxi-i2c.yaml`（`compatible = "allwinner,sunxi-i2c"`）
- **DT 读取器**：`dts/include/dt-compatible/i2c-dt.h`（支持 `sunxi_i2c_dt_read_alias(&i2c, "i2c0")`）

## 核心 API 参考 (`include/drivers/i2c/i2c.h`)

| 函数签名 | 说明 |
| --- | --- |
| `void sunxi_i2c_init(sunxi_i2c_t *i2c_dev)` | 初始化 SCL/SDA 引脚复用、开启时钟门控、复位控制器并设置分频速率（如 100kHz / 400kHz） |
| `int sunxi_i2c_write(sunxi_i2c_t *i2c_dev, uint8_t addr, uint32_t reg, uint8_t data)` | 向 7 位从机地址 `addr` 的寄存器 `reg` 写入单字节 `data`，成功返回 `0` |
| `int sunxi_i2c_read(sunxi_i2c_t *i2c_dev, uint8_t addr, uint32_t reg, uint8_t *data)` | 从 7 位从机地址 `addr` 的寄存器 `reg` 读取单字节至 `*data`，成功返回 `0` |

## 使用示例

```c
#include <dt-compatible/i2c-dt.h>
#include <drivers/i2c/i2c.h>

static sunxi_i2c_t i2c0;
uint8_t chip_id = 0;

if (sunxi_i2c_dt_read_alias(&i2c0, "i2c0") == DRIVER_OK) {
    sunxi_i2c_init(&i2c0);
    sunxi_i2c_read(&i2c0, 0x34, 0x03, &chip_id);
}
```
