---
title: USB 设备与 FEL 协议驱动
description: MUSB/OTG 设备控制器四层架构、DMA 批量传输、WinUSB / 软件 FEL 功能类与 API 参考
---

`drivers/usb/` 包含四层结构的 USB OTG（MUSB 兼容）**设备协议栈**。应用层通过 `sunxi_usb_function_t` 挂载具体功能类（内置 **WinUSB** 与**软件 FEL**），调用 `sunxi_usb_init()` 前需先启动[中断控制器](/zh-cn/drivers/intc/)（`PLIC` / `GIC` / `CLIC`）。

## USB 协议栈四层架构图

```mermaid
flowchart TB
    APP["应用层 (usb_test / 自定义 USB 工具)"] --> FUNC["第 4 层: USB Function 功能类 (drivers/usb/function/)"]
    FUNC --> WINUSB["usb_winusb.c (CONFIG_DRIVER_USB_FUNCTION_WINUSB)"]
    FUNC --> FEL["usb_fel.c (CONFIG_DRIVER_USB_FUNCTION_FEL)<br/>兼容 xfel 协议的软件 FEL 服务端"]

    WINUSB & FEL --> MGR["第 3 层: USB Manager 状态机 (usb_manager.c)<br/>EP0 枚举 / 中断处理 / 外部轮询主循环 / DMA 收发"]
    MGR --> DEV["第 2 层: USB Device & Lowlevel (usb_device.c / usb_lowlevel.c)<br/>端点配置 / FIFO 读写 / Stall / 速率协商"]
    DEV --> CTRL["第 1 层: USB Controller & Platform (usb_controller.c / platform/)<br/>OTG 基址 / VBUS & ID 强制状态 / PHY 与时钟控制"]
```

## USB 设备启动与事件循环流程

```mermaid
flowchart LR
    A["sunxi_usb_attach_function(&func)<br/>挂载 WinUSB 或 FEL 功能描述符与回调"] --> B["sunxi_usb_init()<br/>初始化 PHY、OTG 控制器与中断"]
    B --> C["sunxi_usb_attach()<br/>上拉 D+ 并进入事件主循环"]
    C --> D["IRQ: sunxi_usb_irq()<br/>处理 Reset / EP0 Setup / Bulk IN/OUT 中断"]
    D --> E["主循环: sunxi_usb_extern_loop()<br/>分发 Function 状态机与大数据块 DMA 传输"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/usb/usb.h>`、`<drivers/usb/usb_manager.h>`、`<drivers/usb/function/usb_function.h>`、`<drivers/usb/usb_controller.h>`、`<drivers/usb/platform/usb_platform.h>`、`<dt-compatible/usb-dt.h>`
- **DT 读取器**：`dts/include/dt-compatible/usb-dt.h`

| Kconfig 配置项 | 说明 |
| --- | --- |
| `CONFIG_DRIVER_USB` | 启用 USB Device 控制器与管理核心 |
| `CONFIG_DRIVER_USB_FUNCTION_WINUSB` | 启用免驱 WinUSB 自定义批量传输功能类 |
| `CONFIG_DRIVER_USB_FUNCTION_FEL` | 启用软件 FEL 协议功能类 |

## 返回码（`usb_manager.h`）

- `SUNXI_USB_REQ_SUCCESSED`（`0`）
- `SUNXI_USB_REQ_DEVICE_NOT_SUPPORTED`（`-1`）
- `SUNXI_USB_REQ_UNKNOWN_COMMAND`（`-2`）
- `SUNXI_USB_REQ_UNMATCHED_COMMAND`（`-3`）
- `SUNXI_USB_REQ_DATA_HUNGRY`（`-4`）
- `SUNXI_USB_REQ_OP_ERR`（`-5`）

## 接口说明

### 管理器与功能类接口（`usb_manager.h`、`usb_function.h`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `void sunxi_usb_attach_function(const sunxi_usb_function_t *function)` | `function` `[in]`：具体 USB 功能描述符（如 `&sunxi_usb_function_fel`、`&sunxi_usb_function_winusb` 或自定义 `sunxi_usb_function_t`）。 | 无。需在 `sunxi_usb_init()` 之前绑定。 |
| `int sunxi_usb_init(void)` | 无（读取设备树 USB 节点、使能时钟与 PHY、注册 USB 中断并初始化已绑定功能）。 | 成功返回 `0`，失败返回负值。调用前须先启动中断控制器（`PLIC` / `GIC` / `CLIC`）。 |
| `void sunxi_usb_attach(void)` | 无。 | 进入当前 USB 功能事件主循环，直到功能类退出。 |
| `int sunxi_usb_extern_loop(void)` | 无。 | 执行一次当前功能的 `state_loop()`。返回功能状态；未绑定功能返回负值。 |
| `void sunxi_usb_irq(void *data)` | `data` `[in]`：中断上下文（未使用）。 | 无。处理 USB 杂项与 EP0/Bulk 端点中断。 |
| `void sunxi_usb_ep_reset(void)` / `void sunxi_usb_bulk_ep_reset(void)` | 无。 | 复位 EP0 + Bulk 端点，或仅复位 Bulk 端点。 |
| `int sunxi_usb_send_setup(uint32_t length, const void *buffer)` | `length` `[in]`：应答字节数；`buffer` `[in]`：应答负载（发 ZLP 传 `NULL`）。 | 成功返回 `0`，失败返回负值。供功能类 `standard_req_op` / `nonstandard_req_op` 调用。 |
| `int sunxi_usb_set_address(uint32_t address)` | `address` `[in]`：USB 设备地址（`0..127`）。 | 返回 `SUNXI_USB_REQ_SUCCESSED` 或错误码。 |
| `int sunxi_usb_send_data(void *buffer, uint32_t buffer_size)` | `buffer` `[in]`：发送数据（ZLP 传 `NULL`）；`buffer_size` `[in]`：字节数。 | 成功返回 `0`，失败返回负值。通过 Bulk IN 端点发送。 |
| `int sunxi_usb_start_recv_by_dma(void *mem_base, uint32_t length)` | `mem_base` `[out]`：接收缓冲；`length` `[in]`：Bulk OUT 接收长度。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_usb_get_dma_rx_status(void)` | 无。 | DMA 接收正常结束返回 `0`，出错返回负值。 |
| `int sunxi_usb_get_ep_max(void)` / `sunxi_usb_get_ep_in_type(void)` / `sunxi_usb_get_ep_out_type(void)` | 无。 | 返回协商后的 Bulk 最大包长（64 或 512） / Bulk IN 端点地址 / Bulk OUT 端点地址。 |
| `void sunxi_usb_dump(uint32_t usbc_base, uint32_t ep_index)` | `usbc_base` `[in]`；`ep_index` `[in]`。 | 无。打印控制器与端点寄存器。 |
| `int sunxi_usb_platform_init(const sunxi_usb_t *usb)` / `sunxi_usb_platform_deinit(...)` | `usb` `[in]`：设备树解析得到的 `sunxi_usb_t`。 | 初始化或关闭 USB 时钟、复位与 PHY 胶水逻辑。返回 `0` 或负值。 |

### 底层控制器辅助接口（`usb_controller.h`）

编写自定义传输层时可直接调用：`usb_controller_set_base(otg_no, base)`、`usb_controller_open_otg(otg_no)`（返回句柄 `uintptr_t`）、`usb_controller_close_otg(husb)`、`usb_controller_select_active_ep(husb, ep)`、`usb_controller_config_fifo(husb, ep_type, is_double, size, addr)`、`usb_controller_write_packet(husb, fifo, cnt, buff)`、`usb_controller_read_packet(husb, fifo, cnt, buff)`。

## 使用示例

```c
#include <drivers/clk/clk.h>
#include <drivers/intc/plic.h> /* ARM 平台改为 gic.h */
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

	/* 选择 FEL 功能类（也可替换为 &sunxi_usb_function_winusb） */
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
