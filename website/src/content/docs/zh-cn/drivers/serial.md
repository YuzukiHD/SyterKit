---
title: Serial / UART 串口驱动
description: 16550 兼容 UART 控制器驱动、stdout-path 早期控制台绑定与字符收发 API
---

`drivers/serial/`（`serial.c`、`serial-dt.c`）实现了 16550 兼容 UART 控制器驱动。大多数 SyterKit 应用在启动早期首先初始化该外设：既可以通过 `/chosen/stdout-path` 拉起全局调试控制台，也可以独立实例化多个串口通道与外设通信。

## 初始化与控制台绑定流程

```mermaid
flowchart LR
    DTS["board.dts<br/>chosen { stdout-path = &uart0; }"] --> DTR["serial-dt.h / serial-dt.c<br/>sunxi_serial_dt_read_stdout(&uart)"]
    DTR --> INIT["sunxi_serial_init(&uart)<br/>引脚复用 -> 时钟复位 -> LCR/DLL/DLH 波特率 -> FIFO"]
    INIT --> CON["绑定至 core/uart.c 全局控制台<br/>供 printk / CLI / VT 使用"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/serial/serial.h>`、`<dt-compatible/serial-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_SERIAL`
- **DTS 绑定**：`dts/bindings/serial/allwinner,sunxi-uart.yaml`（`compatible = "allwinner,sunxi-uart"`）
- **DT 读取器**：`dts/include/dt-compatible/serial-dt.h`

## 关键类型

- `sunxi_serial_t`：控制器基址、ID、`uart_clk`、TX/RX `gpio_pin`、`baud_rate`（`UART_BAUDRATE_300`..`UART_BAUDRATE_1500000`）、`parity`（`UART_PARITY_NO`/`ODD`/`EVEN`）、`stop`（`UART_STOP_BIT_0`/`1`）、`dlen`（`UART_DLEN_5`..`8`）。
- 全局控制台实例：`extern sunxi_serial_t uart_dbg;`。

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_serial_init_stdout(void)` | 无（读取 `/chosen/stdout-path`）。 | 初始化 `uart_dbg` 并开启调试串口。成功返回 `0`，失败返回负值。 |
| `int sunxi_serial_dt_read_stdout(sunxi_serial_t *uart)` | 无。 | `uart` `[out]`：从 `stdout-path` 填充配置。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int sunxi_serial_dt_read_alias(sunxi_serial_t *uart, const char *alias)` | `alias` `[in]`：如 `"serial1"`。 | `uart` `[out]`：填充控制器参数。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `void sunxi_serial_init(sunxi_serial_t *uart)` | `uart` `[in]`：已填充参数的串口描述符。 | 无。配置时钟、引脚、波特率分频和线路控制寄存器。 |
| `void sunxi_serial_putc(void *arg, char c)` | `arg` `[in]`：`sunxi_serial_t *`；`c` `[in]`：待发送字节。 | 无。阻塞等待发送 FIFO 空位并写入 `c`。 |
| `void sunxi_serial_flush(void *arg)` | `arg` `[in]`：`sunxi_serial_t *`。 | 无。阻塞等待发送移位寄存器完全发空。 |
| `uint32_t sunxi_serial_get_status(void *arg)` | `arg` `[in]`：`sunxi_serial_t *`。 | 返回原始线路状态寄存器（`LSR`）值。 |
| `int sunxi_serial_tstc(void *arg)` | `arg` `[in]`：`sunxi_serial_t *`。 | 接收缓冲区至少有 1 字节可读时返回 `1`，否则返回 `0`。 |
| `char sunxi_serial_getc(void *arg)` | `arg` `[in]`：`sunxi_serial_t *`。 | 阻塞等待接收 1 字节并返回。 |

## 使用示例

```c
#include <drivers/serial/serial.h>
#include <dt-compatible/serial-dt.h>

int serial_echo_example(void)
{
	/* 1. 初始化默认 stdout 控制台 */
	if (sunxi_serial_init_stdout() != 0)
		return -1;

	/* 2. 通过别名 "serial1" 打开辅助串口 */
	static sunxi_serial_t aux_uart;
	if (sunxi_serial_dt_read_alias(&aux_uart, "serial1") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	sunxi_serial_init(&aux_uart);

	const char *msg = "READY\r\n";
	for (const char *p = msg; *p; p++)
		sunxi_serial_putc(&aux_uart, *p);
	sunxi_serial_flush(&aux_uart);

	/* 非阻塞查询并回显 1 字节 */
	if (sunxi_serial_tstc(&aux_uart)) {
		char ch = sunxi_serial_getc(&aux_uart);
		sunxi_serial_putc(&aux_uart, ch);
	}
	return DRIVER_OK;
}
```
