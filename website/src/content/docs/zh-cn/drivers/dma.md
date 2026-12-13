---
title: DMA 直接内存访问驱动
description: 多通道链式描述符 DMA 控制器驱动架构、通道生命周期、DTS 绑定与完整 API
---

`drivers/dma/dma.c` 实现了多通道链式描述符（Linked Descriptor）DMA 控制器驱动，支持内存到内存（M2M）以及内存与外设（SPI、UART、音频等）间的数据搬运。

## 通道生命周期流程图

```mermaid
flowchart LR
    INIT["sunxi_dma_init(&dma)<br/>开启总线时钟与复位"] --> REQ["sunxi_dma_request(&dma, type)<br/>申请空闲 DMA 通道句柄"]
    REQ --> CFG["sunxi_dma_setting(fd, &cfg)<br/>配置源/目的宽度、突发长度与 DRQ"]
    CFG --> START["sunxi_dma_start(fd, src, dst, bytes)<br/>刷 Cache、填充描述符并启动传输"]
    START --> WAIT["sunxi_dma_querystatus(fd)<br/>轮询等待或通过中断回调通知"]
    WAIT --> STOP["sunxi_dma_stop(fd) &<br/>sunxi_dma_release(fd)"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/dma/dma.h>`、`<drivers/dma/reg.h>`、`<dt-compatible/dma-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_DMA`（支持 `DRIVER_DMA_LOG_*` 独立日志级别）
- **DTS 绑定**：`dts/bindings/dma/allwinner,sunxi-dma.yaml`（`compatible = "allwinner,sunxi-dma"`）
- **DT 读取器**：`dts/include/dt-compatible/dma-dt.h`

## 关键类型

- `sunxi_dma_t`：控制器基址、时钟与 `SUNXI_DMA_MAX`（默认 4）个 64 字节对齐的通道及描述符槽位。
- `sunxi_dma_set_t`：`channel_cfg`（源/目的 DRQ 类型、突发长度、线性/IO 地址模式、8/16/32/64 位数据宽度）、`loop_mode`、`data_block_size`、`wait_cyc`。

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_dma_dt_read_alias(sunxi_dma_t *dma, const char *alias)` | `alias` `[in]`：如 `"dma0"`。 | `dma` `[out]`：填充控制器参数。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `void sunxi_dma_init(sunxi_dma_t *dma)` | `dma` `[in,out]`：DMA 实例。 | 无。释放复位、使能时钟并清空通道池。 |
| `void sunxi_dma_exit(sunxi_dma_t *dma)` | `dma` `[in,out]`：DMA 实例。 | 无。停止所有活跃通道并关闭时钟。 |
| `uintptr_t sunxi_dma_request(sunxi_dma_t *dma, uint32_t dmatype)` | `dma` `[in]`：已初始化控制器；`dmatype` `[in]`：如 `DMAC_DMATYPE_NORMAL`。 | 成功返回非零通道句柄 `dma_fd`；无空闲通道返回 `0`。 |
| `uintptr_t sunxi_dma_request_from_last(sunxi_dma_t *dma, uint32_t dmatype)` | 与 `sunxi_dma_request` 相同，从最大编号通道反向分配。 | 非零 `dma_fd` 或 `0`。 |
| `int sunxi_dma_release(uintptr_t dma_fd)` | `dma_fd` `[in]`：已分配通道句柄。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_dma_setting(uintptr_t dma_fd, sunxi_dma_set_t *cfg)` | `dma_fd` `[in]`；`cfg` `[in]`：DRQ/位宽/突发/寻址模式配置。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_dma_start(uintptr_t dma_fd, uintptr_t saddr, uintptr_t daddr, uint32_t bytes)` | `dma_fd` `[in]`；`saddr` `[in]`：源物理地址；`daddr` `[in]`：目的物理地址；`bytes` `[in]`：传输字节数。 | 成功返回 `0`，失败返回负值。调用前后按需处理数据缓存一致性。 |
| `int sunxi_dma_stop(uintptr_t dma_fd)` | `dma_fd` `[in]`。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_dma_querystatus(uintptr_t dma_fd)` | `dma_fd` `[in]`。 | 传输中返回非零；传输完成返回 `0`。 |
| `int sunxi_dma_install_int(uintptr_t dma_fd, void *p)` | `dma_fd` `[in]`；`p` `[in]`：中断回调函数指针（`void (*)(void)`）。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_dma_enable_int(uintptr_t dma_fd)` / `sunxi_dma_disable_int` / `sunxi_dma_free_int` | `dma_fd` `[in]`。 | 成功返回 `0`，失败返回负值。 |
| `int sunxi_dma_test(sunxi_dma_t *dma, uint32_t *src_addr, uint32_t *dst_addr, uint32_t len)` | `dma` `[in]`；`src_addr` `[in]`、`dst_addr` `[out]`；`len` `[in]`：字节数。 | 成功返回 `0`，失败返回负值。 |

## 使用示例

```c
#include <cache.h>
#include <drivers/dma/dma.h>
#include <dt-compatible/dma-dt.h>

int dma_memcpy_demo(void *dst, const void *src, uint32_t len)
{
	static sunxi_dma_t dma;
	if (sunxi_dma_dt_read_alias(&dma, "dma0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;
	sunxi_dma_init(&dma);

	uintptr_t ch = sunxi_dma_request(&dma, DMAC_DMATYPE_NORMAL);
	if (!ch)
		return -1;

	sunxi_dma_set_t cfg = { 0 };
	cfg.channel_cfg.src_drq_type     = DMAC_CFG_TYPE_DRAM;
	cfg.channel_cfg.src_addr_mode    = DMAC_CFG_SRC_ADDR_TYPE_LINEAR_MODE;
	cfg.channel_cfg.src_burst_length = DMAC_CFG_SRC_8_BURST;
	cfg.channel_cfg.src_data_width   = DMAC_CFG_SRC_DATA_WIDTH_32BIT;
	cfg.channel_cfg.dst_drq_type     = DMAC_CFG_TYPE_DRAM;
	cfg.channel_cfg.dst_addr_mode    = DMAC_CFG_DEST_ADDR_TYPE_LINEAR_MODE;
	cfg.channel_cfg.dst_burst_length = DMAC_CFG_DEST_8_BURST;
	cfg.channel_cfg.dst_data_width   = DMAC_CFG_DEST_DATA_WIDTH_32BIT;

	sunxi_dma_setting(ch, &cfg);
	flush_dcache_range((uintptr_t)src, (uintptr_t)src + len);
	flush_dcache_range((uintptr_t)dst, (uintptr_t)dst + len);

	if (sunxi_dma_start(ch, (uintptr_t)src, (uintptr_t)dst, len) != 0) {
		sunxi_dma_release(ch);
		return -1;
	}
	while (sunxi_dma_querystatus(ch))
		;

	sunxi_dma_stop(ch);
	sunxi_dma_release(ch);
	return DRIVER_OK;
}
```
