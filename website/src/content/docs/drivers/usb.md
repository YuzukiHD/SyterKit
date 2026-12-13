---
title: USB Device & FEL
description: MUSB/OTG device stack four-layer architecture, DMA bulk transfers, WinUSB and software FEL functions, API reference, and usage example
---

`drivers/usb/` implements a four-layer USB OTG (MUSB-compatible) **device stack**. Applications attach a pluggable `sunxi_usb_function_t` class—such as the built-in **WinUSB** or software **FEL** functions—before starting the stack. The [interrupt controller](/drivers/intc/) (`PLIC` / `GIC` / `CLIC`) must be initialized prior to calling `sunxi_usb_init()`.

## Four-Layer Architecture

```mermaid
flowchart TB
    APP["Application (usb_test / custom USB tools)"] --> FUNC["Layer 4: USB Functions (drivers/usb/function/)"]
    FUNC --> WINUSB["usb_winusb.c (CONFIG_DRIVER_USB_FUNCTION_WINUSB)"]
    FUNC --> FEL["usb_fel.c (CONFIG_DRIVER_USB_FUNCTION_FEL)<br/>xfel-compatible software FEL server"]

    WINUSB & FEL --> MGR["Layer 3: USB Manager State Machine (usb_manager.c)<br/>EP0 enumeration / IRQ dispatch / poll loop / DMA"]
    MGR --> DEV["Layer 2: USB Device & Lowlevel (usb_device.c / usb_lowlevel.c)<br/>Endpoint config / FIFO I/O / Stall / Speed negotiation"]
    DEV --> CTRL["Layer 1: USB Controller & Platform (usb_controller.c / platform/)<br/>OTG base / VBUS & ID force state / PHY & clocks"]
```

## Startup & Event Loop Flow

```mermaid
flowchart LR
    A["sunxi_usb_attach_function(&func)<br/>Register WinUSB or FEL descriptors & callbacks"] --> B["sunxi_usb_init()<br/>Initialize PHY, OTG controller & IRQ"]
    B --> C["sunxi_usb_attach()<br/>Pull up D+ and run event loop"]
    C --> D["IRQ: sunxi_usb_irq()<br/>Handle Reset / EP0 Setup / Bulk IN/OUT"]
    D --> E["Main Loop: sunxi_usb_extern_loop()<br/>Drive function state machine & bulk DMA"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/usb/usb.h>`, `<drivers/usb/usb_manager.h>`, `<drivers/usb/function/usb_function.h>`, `<drivers/usb/usb_controller.h>`, `<drivers/usb/platform/usb_platform.h>`, `<dt-compatible/usb-dt.h>`
- **DT Reader**: `dts/include/dt-compatible/usb-dt.h`

| Kconfig Option | Description |
| --- | --- |
| `CONFIG_DRIVER_USB` | Enable USB device controller and manager core |
| `CONFIG_DRIVER_USB_FUNCTION_WINUSB` | Enable driverless WinUSB bulk transfer function |
| `CONFIG_DRIVER_USB_FUNCTION_FEL` | Enable software FEL protocol function |

## Return Codes (`usb_manager.h`)

- `SUNXI_USB_REQ_SUCCESSED` (`0`)
- `SUNXI_USB_REQ_DEVICE_NOT_SUPPORTED` (`-1`)
- `SUNXI_USB_REQ_UNKNOWN_COMMAND` (`-2`)
- `SUNXI_USB_REQ_UNMATCHED_COMMAND` (`-3`)
- `SUNXI_USB_REQ_DATA_HUNGRY` (`-4`)
- `SUNXI_USB_REQ_OP_ERR` (`-5`)

## API Reference

### Manager & Function Interfaces (`usb_manager.h`, `usb_function.h`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `void sunxi_usb_attach_function(const sunxi_usb_function_t *function)` | `function` `[in]`: concrete function descriptor (e.g. `&sunxi_usb_function_fel`, `&sunxi_usb_function_winusb`, or a custom `sunxi_usb_function_t`). | None. Binds the active USB device class before `sunxi_usb_init()`. |
| `int sunxi_usb_init(void)` | None (reads DT USB node, enables clocks/PHY, registers USB IRQ, initializes attached function). | `0` on success, negative on error. Interrupt controller (`PLIC` / `GIC` / `CLIC`) must be initialized first. |
| `void sunxi_usb_attach(void)` | None. | Runs the active USB function event loop until the function exits. |
| `int sunxi_usb_extern_loop(void)` | None. | Runs a single iteration of the active function's `state_loop()`. Returns function status, or negative if no function attached. |
| `void sunxi_usb_irq(void *data)` | `data` `[in]`: IRQ context (unused). | None. Services pending USB misc and EP0/bulk interrupts. |
| `void sunxi_usb_ep_reset(void)` / `void sunxi_usb_bulk_ep_reset(void)` | None. | Resets EP0 + bulk endpoints, or bulk endpoints only. |
| `int sunxi_usb_send_setup(uint32_t length, const void *buffer)` | `length` `[in]`: response byte count; `buffer` `[in]`: response payload (or `NULL` for ZLP). | `0` on success, negative on error. Used by function `standard_req_op` / `nonstandard_req_op`. |
| `int sunxi_usb_set_address(uint32_t address)` | `address` `[in]`: USB address (`0..127`). | `SUNXI_USB_REQ_SUCCESSED` or error code. |
| `int sunxi_usb_send_data(void *buffer, uint32_t buffer_size)` | `buffer` `[in]`: payload (or `NULL` for ZLP); `buffer_size` `[in]`: byte count. | `0` on success, negative on error. Transmits via bulk IN endpoint. |
| `int sunxi_usb_start_recv_by_dma(void *mem_base, uint32_t length)` | `mem_base` `[out]`: destination buffer; `length` `[in]`: bytes to receive on bulk OUT. | `0` on success, negative on error. |
| `int sunxi_usb_get_dma_rx_status(void)` | None. | `0` if DMA RX finished cleanly, negative on error. |
| `int sunxi_usb_get_ep_max(void)` / `sunxi_usb_get_ep_in_type(void)` / `sunxi_usb_get_ep_out_type(void)` | None. | Negotiated bulk max packet size (64 or 512) / bulk IN endpoint address / bulk OUT endpoint address. |
| `void sunxi_usb_dump(uint32_t usbc_base, uint32_t ep_index)` | `usbc_base` `[in]`; `ep_index` `[in]`. | None. Prints controller & endpoint registers. |
| `int sunxi_usb_platform_init(const sunxi_usb_t *usb)` / `sunxi_usb_platform_deinit(...)` | `usb` `[in]`: DT-populated `sunxi_usb_t`. | Enables/disables USB clocks, resets, and PHY glue. Returns `0` or negative. |

### Low-Level Controller Helpers (`usb_controller.h`)

For custom USB transports: `usb_controller_set_base(otg_no, base)`, `usb_controller_open_otg(otg_no)` (returns handle `uintptr_t`), `usb_controller_close_otg(husb)`, `usb_controller_select_active_ep(husb, ep)`, `usb_controller_config_fifo(husb, ep_type, is_double, size, addr)`, `usb_controller_write_packet(husb, fifo, cnt, buff)`, `usb_controller_read_packet(husb, fifo, cnt, buff)`.

## Usage Example

```c
#include <drivers/clk/clk.h>
#include <drivers/intc/plic.h> /* or gic.h */
#include <drivers/serial/serial.h>
#include <drivers/usb/usb.h>
#include <log.h>

int usb_fel_gadget_demo(void)
{
	if (sunxi_serial_init_stdout() != 0)
		return -1;
	if (sunxi_plic_startup() != DRIVER_OK)
		return -1;

	sunxi_clk_init();

	/* Select FEL device function (or &sunxi_usb_function_winusb) */
	sunxi_usb_attach_function(&sunxi_usb_function_fel);
	if (sunxi_usb_init() != 0) {
		pr_err("USB: init failed\n");
		return -1;
	}

	pr_info("USB: waiting for host connection\n");
	sunxi_usb_attach();
	return DRIVER_OK;
}
```
