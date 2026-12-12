---
title: CLK 时钟与复位驱动
description: 全志 CCU 时钟树初始化、PLL 调频、CPU/NPU 动态设频与多 SoC 实现架构及完整 API
---

`drivers/clk/` 负责全志 SoC 时钟控制单元（CCU）的早期预初始化、主 PLL 锁相环配置（CPUX、DDR、Peri0/Peri1、Video/Display）、AHB/APB/MBUS 总线分频与时钟树转储诊断。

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
    D --> E["sunxi_clk_cpu_set_freq(mhz)<br/>(可选) 配合 PMU 升压后动态超频"]
    E --> F["sunxi_clk_dump()<br/>串口打印各 PLL 与总线实测频率"]
```

## Kconfig 配置

- `CONFIG_DRIVER_CLK`：启用时钟驱动框架与当前 SoC 对应的 `clk-sun*.c`。
- `CONFIG_DRIVER_CLK_LOG_*`：独立设置时钟驱动日志级别。

## 核心 API 参考 (`include/drivers/clk/clk.h`)

| 函数签名 | 说明 |
| --- | --- |
| `void sunxi_clk_preinit(void)` | 最早阶段的时钟预初始化（部分 SoC 如 `sun55iw3` 在串口/PMU 前调用） |
| `void sunxi_clk_init(void)` | 执行完整芯片 CCU 初始化，配置 CPU、外设与总线主时钟 |
| `int sunxi_clk_cpu_set_freq(uint32_t mhz)` | 动态调整 CPU 主频至指定 MHz（返回 `0` 成功，负值表示不支持或失败） |
| `int sunxi_clk_npu_set_freq(uint32_t mhz)` | 动态设置 NPU 时钟频率（MHz） |
| `void sunxi_clk_reset(void)` | 复位时钟配置回安全状态（常用于跳转前或返回 FEL 前） |
| `void sunxi_clk_dump(void)` | 遍历并打印当前各 PLL 与总线时钟频率 |
| `uint32_t sun300iw1_clk_get_hosc_rate(void)` | （`sun300iw1` 专有）自动探测 24MHz/40MHz 晶振频率 |
| `void sun55iw3_clk_set_cpu_pll(uint32_t freq)` | （`sun55iw3` 专有）设置大核集群 PLL 频率 |

## 使用示例

```c
#include <drivers/clk/clk.h>

void board_clock_setup(void)
{
    sunxi_clk_init();
    sunxi_clk_cpu_set_freq(1008);
    sunxi_clk_dump();
}
```
