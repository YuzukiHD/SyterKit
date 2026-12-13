---
title: DMA Controller
description: Multi-channel linked-descriptor DMA controller driver architecture, channel lifecycle, DTS binding, and API
---

`drivers/dma/dma.c` implements the multi-channel linked-descriptor DMA controller driver for zero-CPU memory-to-memory (M2M) copies and peripheral transfers (SPI, UART, audio, etc.).

## Channel Lifecycle Flow

```mermaid
flowchart LR
    INIT["sunxi_dma_init(&dma)<br/>Enable bus clocks and release reset"] --> REQ["sunxi_dma_request(&dma, type)<br/>Allocate a free DMA channel handle"]
    REQ --> CFG["sunxi_dma_setting(fd, &cfg)<br/>Configure src/dst width, burst length & DRQ"]
    CFG --> START["sunxi_dma_start(fd, src, dst, bytes)<br/>Flush cache, fill descriptor & start transfer"]
    START --> WAIT["sunxi_dma_querystatus(fd)<br/>Poll completion or handle IRQ callback"]
    WAIT --> STOP["sunxi_dma_stop(fd) &<br/>sunxi_dma_release(fd)"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/dma/dma.h>`, `<drivers/dma/reg.h>`, `<dt-compatible/dma-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_DMA` (with per-driver `DRIVER_DMA_LOG_*` log levels)
- **DTS Binding**: `dts/bindings/dma/allwinner,sunxi-dma.yaml` (`compatible = "allwinner,sunxi-dma"`)
- **DT Reader**: `dts/include/dt-compatible/dma-dt.h`

## Key Types

- `sunxi_dma_t`: controller base, clocks, and `SUNXI_DMA_MAX` (default 4) channel/descriptor slots (64-byte aligned).
- `sunxi_dma_set_t`: `channel_cfg` (source/destination DRQ type, burst length, linear/IO address mode, 8/16/32/64-bit data width), `loop_mode`, `data_block_size`, `wait_cyc`.

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_dma_dt_read_alias(sunxi_dma_t *dma, const char *alias)` | `alias` `[in]`: e.g. `"dma0"`. | `dma` `[out]`: populated controller descriptor. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `void sunxi_dma_init(sunxi_dma_t *dma)` | `dma` `[in,out]`: DMA controller instance. | None. Releases reset, enables clocks, clears channel pool. |
| `void sunxi_dma_exit(sunxi_dma_t *dma)` | `dma` `[in,out]`: DMA controller instance. | None. Stops active channels and disables DMA clocks. |
| `uintptr_t sunxi_dma_request(sunxi_dma_t *dma, uint32_t dmatype)` | `dma` `[in]`: initialized controller; `dmatype` `[in]`: e.g. `DMAC_DMATYPE_NORMAL`. | Non-zero opaque channel handle `dma_fd` on success; `0` if no free channel. |
| `uintptr_t sunxi_dma_request_from_last(sunxi_dma_t *dma, uint32_t dmatype)` | Same as `sunxi_dma_request`, allocates starting from the highest channel index. | Non-zero `dma_fd` or `0` on failure. |
| `int sunxi_dma_release(uintptr_t dma_fd)` | `dma_fd` `[in]`: allocated channel handle. | `0` on success, negative on error. |
| `int sunxi_dma_setting(uintptr_t dma_fd, sunxi_dma_set_t *cfg)` | `dma_fd` `[in]`: channel handle; `cfg` `[in]`: channel DRQ/width/burst/mode config. | `0` on success, negative on error. |
| `int sunxi_dma_start(uintptr_t dma_fd, uintptr_t saddr, uintptr_t daddr, uint32_t bytes)` | `dma_fd` `[in]`: configured handle; `saddr` `[in]`: source physical address; `daddr` `[in]`: destination physical address; `bytes` `[in]`: transfer length. | `0` on success, negative on error. Clean/invalidate caches around DMA buffers as needed. |
| `int sunxi_dma_stop(uintptr_t dma_fd)` | `dma_fd` `[in]`: channel handle. | `0` on success, negative on error. |
| `int sunxi_dma_querystatus(uintptr_t dma_fd)` | `dma_fd` `[in]`: channel handle. | Non-zero while channel is still busy; `0` when transfer is complete. |
| `int sunxi_dma_install_int(uintptr_t dma_fd, void *p)` | `dma_fd` `[in]`: handle; `p` `[in]`: callback function pointer (`void (*)(void)`). | `0` on success, negative on error. |
| `int sunxi_dma_enable_int(uintptr_t dma_fd)` / `sunxi_dma_disable_int` / `sunxi_dma_free_int` | `dma_fd` `[in]`: channel handle. | `0` on success, negative on error. |
| `int sunxi_dma_test(sunxi_dma_t *dma, uint32_t *src_addr, uint32_t *dst_addr, uint32_t len)` | `dma` `[in]`: controller; `src_addr` `[in]`, `dst_addr` `[out]`: buffers; `len` `[in]`: byte count. | `0` on success, negative on error. |

## Usage Example

```c
#include <cache.h>
#include <drivers/dma/dma.h>
#include <dt-compatible/dma-dt.h>
#include <string.h>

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
