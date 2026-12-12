---
title: DMA 直接内存访问驱动
description: 全志多通道链式描述符 DMA 控制器驱动架构、通道生命周期、DTS 绑定与完整 API
---

`drivers/dma/dma.c` 实现了全志多通道链式描述符（Linked Descriptor）DMA 控制器驱动，支持内存到内存（M2M）以及内存与外设（SPI、UART、Audio 等）间的高速零 CPU 搬运。

## 通道生命周期流程图

```mermaid
flowchart LR
    INIT["sunxi_dma_init(&dma)<br/>开启总线时钟与复位"] --> REQ["sunxi_dma_request(&dma, type)<br/>申请空闲 DMA 通道句柄"]
    REQ --> CFG["sunxi_dma_setting(fd, &cfg)<br/>配置源/目的宽度、突发长度与 DRQ"]
    CFG --> START["sunxi_dma_start(fd, src, dst, bytes)<br/>刷 Cache、填充描述符并启动传输"]
    START --> WAIT["sunxi_dma_querystatus(fd)<br/>轮询等待或通过中断回调通知"]
    WAIT --> STOP["sunxi_dma_stop(fd) &<br/>sunxi_dma_release(fd)"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_DMA`（支持 `DRIVER_DMA_LOG_*` 独立日志）
- **DTS 绑定**：`dts/bindings/dma/allwinner,sunxi-dma.yaml`（`compatible = "allwinner,sunxi-dma"`）
- **DT 读取器**：`dts/include/dt-compatible/dma-dt.h`

## 核心 API 参考 (`include/drivers/dma/dma.h`)

| 函数签名 | 说明 |
| --- | --- |
| `void sunxi_dma_init(sunxi_dma_t *dma)` | 初始化 DMA 控制器时钟、复位与通道池 |
| `void sunxi_dma_exit(sunxi_dma_t *dma)` | 停止所有通道并关闭 DMA 控制器 |
| `uintptr_t sunxi_dma_request(sunxi_dma_t *dma, uint32_t dmatype)` | 从通道 0 起顺序申请一个空闲通道句柄 |
| `uintptr_t sunxi_dma_request_from_last(sunxi_dma_t *dma, uint32_t dmatype)` | 从最高编号通道反向申请空闲通道 |
| `int sunxi_dma_release(uintptr_t dma_fd)` | 释放已申请的 DMA 通道句柄 |
| `int sunxi_dma_setting(uintptr_t dma_fd, sunxi_dma_set_t *cfg)` | 配置传输方向、源/目的数据宽度、Burst 长度与外设 DRQ 号 |
| `int sunxi_dma_start(uintptr_t dma_fd, uintptr_t saddr, uintptr_t daddr, uint32_t bytes)` | 构建硬件描述符链并启动 DMA 传输 |
| `int sunxi_dma_stop(uintptr_t dma_fd)` | 中止当前通道传输 |
| `int sunxi_dma_querystatus(uintptr_t dma_fd)` | 查询传输状态（非 0 表示仍在传输，0 表示完成） |
| `int sunxi_dma_install_int(uintptr_t dma_fd, void *p)` / `enable_int` / `disable_int` / `free_int` | 注册、使能、禁用与注销通道中断处理 |
| `int sunxi_dma_test(sunxi_dma_t *dma, uint32_t *src_addr, uint32_t *dst_addr, uint32_t len)` | 内置 M2M 搬运与数据一致性自测函数 |
