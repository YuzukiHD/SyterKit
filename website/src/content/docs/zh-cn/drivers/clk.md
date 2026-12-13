---
title: CLK 时钟与复位驱动
description: CCU 时钟树初始化、PLL 配置、CPU/NPU 动态设频与多 SoC 实现架构及完整 API
---

`drivers/clk/` 负责时钟控制单元（CCU）的早期预初始化、主 PLL 锁相环配置（CPUX、DDR、Peri0/Peri1、Video/Display）、AHB/APB/MBUS 总线分频与时钟树诊断输出。

## 架构与多 SoC 支持

```mermaid
flowchart TB
    APP["应用层 (main.c)"] --> CORE["drivers/clk/clk.c<br/>统一弱符号/公共入口"]
    CORE --> SOC["Kconfig 静态选中唯一 SoC 实现"]
    SOC --> S1["sun8iw20 / sun8iw21 / sun8iw22"]
    SOC --> S2["sun20iw1 / sun252iw1 / sun252iw2 / sun300iw1"]
    SOC --> S3["sun50iw9 / sun50iw10"]
    SOC --> S4["sun55iw3 / sun55iw6 / sun60iw2 / sun65iw1"]
```

## 初始化流程

```mermaid
flowchart LR
    A["sunxi_clk_preinit()<br/>(可选) 早期高频 HOSC/关键时钟准备"] --> B["sunxi_clk_init()<br/>切换安全时钟源 -> 配置 PLL_CPU / PLL_PERI / MBUS"]
    B --> C["等待 PLL Lock 稳定位"]
    C --> D["切换 CPU/AHB/APB 至目标 PLL"]
    D --> E["sunxi_clk_cpu_set_freq(mhz)<br/>(可选) 配合 PMU 升压后动态调频"]
    E --> F["sunxi_clk_dump()<br/>串口打印各 PLL 与总线实测频率"]
```

## 头文件与 Kconfig

- **头文件**：`<drivers/clk/clk.h>`
- **Kconfig**：
  - `CONFIG_DRIVER_CLK`：启用时钟驱动框架与当前目标 SoC 对应的 `clk-sun*.c`。
  - `CONFIG_DRIVER_CLK_LOG_*`：独立设置时钟驱动日志级别。
- **DTS 绑定**：按 SoC 静态链接；各外设驱动通过自身设备树节点填充 `sunxi_clk_t` 门控与复位寄存器。

## 关键类型

`sunxi_clk_t` 描述外设总线门控、复位位与父时钟频率（供 UART、I2C、SPI、PWM、DMA、SDHCI 等设备树读取器填充）：

```c
typedef struct {
	uintptr_t gate_reg_base;
	uint32_t gate_reg_offset;
	uintptr_t rst_reg_base;
	uint32_t rst_reg_offset;
	uint32_t parent_clk;
} sunxi_clk_t;
```

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `void sunxi_clk_preinit(void)` | 无 | 无。执行 `sunxi_clk_init()` 前必需的早期时钟配置。 |
| `void sunxi_clk_init(void)` | 无 | 无。初始化系统 PLL、CPU 时钟与总线分频。 |
| `int sunxi_clk_cpu_set_freq(uint32_t mhz)` | `mhz` `[in]`：目标 CPU PLL 频率（MHz，支持平台上为 24 的倍数）。升频前需先调高核心电压。 | 成功返回 `0`；不支持该频率或 PLL 未锁定返回负值。 |
| `int sunxi_clk_npu_set_freq(uint32_t mhz)` | `mhz` `[in]`：目标 NPU PLL 频率（MHz，24 的倍数，最高 6144）。需在 NPU 模块时钟已开启且处于空闲状态时调用。 | 成功返回 `0`；无法合成该频率返回 `-1`；PLL 锁定失败返回 `-2`（保持原时钟不变）。 |
| `void sunxi_clk_reset(void)` | 无 | 无。将时钟树恢复为上电默认状态。 |
| `void sunxi_clk_dump(void)` | 无 | 无。通过 `printk` 打印当前 PLL 与总线频率。 |

## 使用示例

```c
#include <drivers/clk/clk.h>
#include <drivers/serial/serial.h>
#include <log.h>

int board_clock_setup(void)
{
	sunxi_clk_preinit();
	sunxi_clk_init();

	/* 可选：在 PMU 提升核心电压后，将 CPU PLL 调整至 1200 MHz */
	if (sunxi_clk_cpu_set_freq(1200) != 0) {
		pr_err("CLK: failed to set CPU PLL to 1200 MHz\n");
		return -1;
	}

	sunxi_clk_dump();
	return 0;
}
```
