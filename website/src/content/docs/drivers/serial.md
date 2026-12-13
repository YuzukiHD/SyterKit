---
title: Serial / UART
description: 16550-compatible UART controller driver, stdout-path early console binding, and character I/O API
---

`drivers/serial/` (`serial.c`, `serial-dt.c`) implements the 16550-compatible UART controller driver. It is typically the first peripheral initialized by SyterKit applications: it supports bringing up the global debug console automatically from `/chosen/stdout-path`, as well as instantiating additional UART ports for peripheral communication.

## Initialization & Console Binding Flow

```mermaid
flowchart LR
    DTS["board.dts<br/>chosen { stdout-path = &uart0; }"] --> DTR["serial-dt.h / serial-dt.c<br/>sunxi_serial_dt_read_stdout(&uart)"]
    DTR --> INIT["sunxi_serial_init(&uart)<br/>Pin mux -> clock/reset -> LCR/DLL/DLH baud -> FIFO"]
    INIT --> CON["Bind to core/uart.c global console<br/>used by printk / CLI / VT"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/serial/serial.h>`, `<dt-compatible/serial-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_SERIAL`
- **DTS Binding**: `dts/bindings/serial/allwinner,sunxi-uart.yaml` (`compatible = "allwinner,sunxi-uart"`)
- **DT Reader**: `dts/include/dt-compatible/serial-dt.h`

## Key Types

- `sunxi_serial_t`: controller base, ID, `uart_clk`, TX/RX `gpio_pin`, `baud_rate` (`UART_BAUDRATE_300`..`UART_BAUDRATE_1500000`), `parity` (`UART_PARITY_NO`/`ODD`/`EVEN`), `stop` (`UART_STOP_BIT_0`/`1`), `dlen` (`UART_DLEN_5`..`8`).
- Global console descriptor: `extern sunxi_serial_t uart_dbg;`.

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_serial_init_stdout(void)` | None (reads `/chosen/stdout-path`). | Initializes `uart_dbg` and enables the console UART. Returns `0` on success, negative on error. |
| `int sunxi_serial_dt_read_stdout(sunxi_serial_t *uart)` | None. | `uart` `[out]`: populated from `stdout-path`. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int sunxi_serial_dt_read_alias(sunxi_serial_t *uart, const char *alias)` | `alias` `[in]`: e.g. `"serial1"`. | `uart` `[out]`: populated controller config. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `void sunxi_serial_init(sunxi_serial_t *uart)` | `uart` `[in]`: populated UART descriptor. | None. Enables clock/pins and programs divisor and line control registers. |
| `void sunxi_serial_putc(void *arg, char c)` | `arg` `[in]`: `sunxi_serial_t *`; `c` `[in]`: byte to transmit. | None. Blocks until TX FIFO accepts `c`. |
| `void sunxi_serial_flush(void *arg)` | `arg` `[in]`: `sunxi_serial_t *`. | None. Blocks until TX shift register is empty. |
| `uint32_t sunxi_serial_get_status(void *arg)` | `arg` `[in]`: `sunxi_serial_t *`. | Raw Line Status Register (`LSR`) value. |
| `int sunxi_serial_tstc(void *arg)` | `arg` `[in]`: `sunxi_serial_t *`. | `1` if at least one RX byte is ready, `0` otherwise. |
| `char sunxi_serial_getc(void *arg)` | `arg` `[in]`: `sunxi_serial_t *`. | Blocks until a byte arrives and returns it. |

## Usage Example

```c
#include <drivers/serial/serial.h>
#include <dt-compatible/serial-dt.h>

int serial_echo_example(void)
{
	/* 1. Initialize default stdout console */
	if (sunxi_serial_init_stdout() != 0)
		return -1;

	/* 2. Open a secondary UART from DTS alias "serial1" */
	static sunxi_serial_t aux_uart;
	if (sunxi_serial_dt_read_alias(&aux_uart, "serial1") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	sunxi_serial_init(&aux_uart);

	const char *msg = "READY\r\n";
	for (const char *p = msg; *p; p++)
		sunxi_serial_putc(&aux_uart, *p);
	sunxi_serial_flush(&aux_uart);

	/* Non-blocking poll then echo one byte */
	if (sunxi_serial_tstc(&aux_uart)) {
		char ch = sunxi_serial_getc(&aux_uart);
		sunxi_serial_putc(&aux_uart, ch);
	}
	return DRIVER_OK;
}
```
