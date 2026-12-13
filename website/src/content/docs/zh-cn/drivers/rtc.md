---
title: RTC 实时时钟与启动模式驱动
description: RTC 通用保持寄存器 (GPR)、软复位进 FEL 标志、DRAM 参数指针与启动模式传递 API
---

`drivers/rtc/rtc.c` 封装了常开域 RTC 的**通用保持寄存器（GPR, General Purpose Registers）**读写接口。这些寄存器在软复位和掉电保持期间不会丢失数据，可用于触发下次重启进入 USB FEL 刷机模式、记录启动耗时基准，以及在启动阶段间传递启动模式和 DRAM 参数地址。

## RTC 保持寄存器典型用途

```mermaid
flowchart LR
    GPR["RTC General Purpose Registers"] --> FEL["rtc_set_fel_flag() / probe / clear<br/>软重启自动进入 BROM USB FEL"]
    GPR --> BOOT["rtc_set_bootmode_flag() / get<br/>传递 Recovery / Fastboot / Normal 模式"]
    GPR --> TIME["rtc_set_start_time_ms()<br/>记录开机耗时统计基准"]
    GPR --> DRAM["rtc_set_dram_para()<br/>暂存 DRAM 参数物理地址供后续阶段使用"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/rtc/rtc.h>`、`<dt-compatible/rtc-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_RTC`
- **DTS 绑定**：`dts/bindings/rtc/allwinner,sunxi-rtc.yaml`（`compatible = "allwinner,sunxi-rtc"`）
- **DT 读取器**：`dts/include/dt-compatible/rtc-dt.h`

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_rtc_dt_read_alias(sunxi_rtc_t *rtc, const char *alias)` | `alias` `[in]`：如 `"rtc0"`。 | `rtc` `[out]`：填充通用寄存器基址与范围。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `void rtc_write_data(const sunxi_rtc_t *rtc, int index, uint32_t val)` | `rtc` `[in]`：RTC 实例；`index` `[in]`：32 位槽位索引；`val` `[in]`：待写入值。 | 无。 |
| `uint32_t rtc_read_data(const sunxi_rtc_t *rtc, int index)` | `rtc` `[in]`：RTC 实例；`index` `[in]`：槽位索引。 | 返回 32 位寄存器值（非法时返回 `0`）。 |
| `void rtc_set_fel_flag(const sunxi_rtc_t *rtc)` | `rtc` `[in]`：RTC 实例。 | 无。向 `RTC_FEL_INDEX`（`2`）写入 `EFEX_FLAG`（`0x5AA5A55A`）。 |
| `uint32_t rtc_probe_fel_flag(const sunxi_rtc_t *rtc)` | `rtc` `[in]`：RTC 实例。 | 若存在 `EFEX_FLAG` 返回 `1`，否则返回 `0`。 |
| `void rtc_clear_fel_flag(const sunxi_rtc_t *rtc)` | `rtc` `[in]`：RTC 实例。 | 无。清除 `RTC_FEL_INDEX` 槽位。 |
| `void rtc_set_start_time_ms(const sunxi_rtc_t *rtc)` | `rtc` `[in]`：RTC 实例。 | 无。记录当前毫秒级运行时间。 |
| `void rtc_set_dram_para(const sunxi_rtc_t *rtc, uint32_t dram_para_addr)` | `rtc` `[in]`：RTC 实例；`dram_para_addr` `[in]`：DRAM 参数物理地址。 | 无。写入并回读校验 `RTC_DRAM_PARA_ADDR`（`3`）槽位。 |
| `int rtc_set_bootmode_flag(const sunxi_rtc_t *rtc, uint8_t flag)` | `rtc` `[in]`：RTC 实例；`flag` `[in]`：启动模式字节。 | 成功返回 `0`，失败返回负值。 |
| `int rtc_get_bootmode_flag(const sunxi_rtc_t *rtc)` | `rtc` `[in]`：RTC 实例。 | 返回保存的启动模式字节（失败返回负值）。 |

## 使用示例

```c
#include <drivers/rtc/rtc.h>
#include <dt-compatible/rtc-dt.h>
#include <log.h>

int rtc_bootflag_demo(void)
{
	sunxi_rtc_t rtc;
	if (sunxi_rtc_dt_read_alias(&rtc, "rtc0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	if (rtc_probe_fel_flag(&rtc)) {
		pr_info("RTC: FEL flag detected, clearing before next boot\n");
		rtc_clear_fel_flag(&rtc);
	}

	rtc_set_bootmode_flag(&rtc, 0x01);
	int mode = rtc_get_bootmode_flag(&rtc);
	pr_info("RTC: bootmode=0x%02x, custom[0]=0x%08x\n", mode, rtc_read_data(&rtc, 0));
	return DRIVER_OK;
}
```
