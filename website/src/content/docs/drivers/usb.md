---
title: USB 设备与 FEL 协议驱动
description: 全志 MUSB/OTG 设备控制器分层架构、DMA 批量传输以及 WinUSB / 软 FEL Function 插件开发指南
---

`drivers/usb/` 实现了全志片上 USB OTG（MUSB 兼容）的 **Device（从机）协议栈**，采用高度解耦的四层结构，允许应用层以可插拔的 `sunxi_usb_function_t` 形态挂载不同的 USB 功能类（内置 **WinUSB** 与 **软件 FEL**）。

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
    B --> C["sunxi_usb_attach()<br/>上拉 D+ 通知主机枚举"]
    C --> D["IRQ: sunxi_usb_irq()<br/>处理 Reset / EP0 Setup / Bulk IN/OUT 中断"]
    D --> E["主循环: sunxi_usb_extern_loop()<br/>分发 Function 状态机与大数据块 DMA 传输"]
```

## Kconfig 配置选项

| 配置项 | 说明 |
| --- | --- |
| `CONFIG_DRIVER_USB` | 启用 USB Device 控制器与管理核心 |
| `CONFIG_DRIVER_USB_FUNCTION_WINUSB` | 启用免驱 WinUSB 自定义批量传输功能类 |
| `CONFIG_DRIVER_USB_FUNCTION_FEL` | 启用软件实现的 FEL 协议功能类 |

## 核心 API 参考 (`include/drivers/usb/`)

### 顶层管理接口 (`usb_manager.h`)
| 函数签名 | 说明 |
| --- | --- |
| `void sunxi_usb_attach_function(const sunxi_usb_function_t *function)` | 注册目标 USB 功能类（提供描述符表与 Setup/Bulk 回调） |
| `int sunxi_usb_init(void)` | 初始化 USB OTG 硬件、PHY 与管理器上下文 |
| `void sunxi_usb_attach(void)` | 软件连接 USB 总线触发主机枚举 |
| `void sunxi_usb_irq(void *data)` | USB 中断服务程序（需注册至 INTC 或轮询调用） |
| `int sunxi_usb_extern_loop(void)` | 驱动 Function 业务逻辑的主循环函数 |
| `int sunxi_usb_send_setup(uint32_t length, const void *buffer)` | 通过 EP0 发送控制传输应答数据 |
| `int sunxi_usb_send_data(void *buffer, uint32_t buffer_size)` | 通过 Bulk IN 端点发送数据至主机 |
| `int sunxi_usb_start_recv_by_dma(void *mem_base, uint32_t length)` / `sunxi_usb_get_dma_rx_status(void)` | 启动 Bulk OUT DMA 接收并查询传输状态 |
| `void sunxi_usb_ep_reset(void)` / `void sunxi_usb_bulk_ep_reset(void)` | 复位全部端点或 Bulk 端点状态 |
| `void sunxi_usb_dump(uint32_t usbc_base, uint32_t ep_index)` | 转储控制器及指定端点寄存器调试信息 |
