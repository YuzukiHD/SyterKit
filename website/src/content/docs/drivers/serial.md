---
title: Serial / UART 串口驱动
description: 全志 16550 兼容 UART 控制器驱动、stdout-path 早期控制台绑定与字符收发 API
---

`drivers/serial/`（`serial.c`、`serial-dt.c`）实现了全志 16550 兼容 UART 控制器驱动。它是几乎所有 SyterKit 应用初始化的第一个外设，既支持通过 `chosen/stdout-path` 一键拉起全局调试控制台，也支持独立实例化多个额外 UART 通道与外设通信。

## 初始化与控制台绑定流程

```mermaid
flowchart LR
    DTS["board.dts<br/>chosen { stdout-path = &uart0; }"] --> DTR["serial-dt.h / serial-dt.c<br/>sunxi_serial_dt_read_stdout(&uart)"]
    DTR --> INIT["sunxi_serial_init(&uart)<br/>引脚复用 -> 时钟复位 -> LCR/DLL/DLH 波特率 -> FIFO"]
    INIT --> CON["绑定至 core/uart.c 全局控制台<br/>供 printk / CLI / VT 使用"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_SERIAL`
- **DTS 绑定**：`dts/bindings/serial/allwinner,sunxi-uart.yaml`（`compatible = "allwinner,sunxi-uart"`）
- **DT 读取器**：`dts/include/dt-compatible/serial-dt.h`

## 核心 API 参考 (`include/drivers/serial/serial.h`)

| 函数签名 | 说明 |
| --- | --- |
| `int sunxi_serial_init_stdout(void)` | 便捷入口：自动从 DTS `chosen/stdout-path` 读取配置并初始化默认控制台串口 |
| `void sunxi_serial_init(sunxi_serial_t *uart)` | 初始化指定 UART 实例的引脚、时钟、波特率、数据位、停止位与奇偶校验 |
| `void sunxi_serial_putc(void *arg, char c)` | 阻塞发送单个字符 |
| `void sunxi_serial_flush(void *arg)` | 等待硬件发送 FIFO 与移位寄存器彻底排空（切换时钟或跳转内核前调用） |
| `int sunxi_serial_tstc(void *arg)` | 非阻塞检测接收 FIFO 是否有可读字符（非 0 表示有数据） |
| `char sunxi_serial_getc(void *arg)` | 阻塞读取一个接收字符 |
| `uint32_t sunxi_serial_get_status(void *arg)` | 读取 UART 线路状态寄存器（LSR） |
