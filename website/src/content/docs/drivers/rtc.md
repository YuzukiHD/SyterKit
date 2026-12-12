---
title: RTC 实时时钟与启动模式驱动
description: 全志 RTC 通用保持寄存器 (GPR)、软复位进 FEL 标志、DRAM 参数指针与启动模式传递 API
---

在全志 SoC 中，RTC 模块除了计时外，还提供一组掉电/软复位期间数据不丢失的**通用保持寄存器（GPR, General Purpose Registers）**。`drivers/rtc/rtc.c` 封装了对 GPR 的读写，用于实现“重启进入 USB FEL 刷机模式”、记录启动时间戳以及在 Boot 阶段间传递启动模式和 DRAM 参数地址。

## RTC 保持寄存器典型用途

```mermaid
flowchart LR
    GPR["RTC General Purpose Registers"] --> FEL["rtc_set_fel_flag() / probe / clear<br/>软重启自动进入 BROM USB FEL"]
    GPR --> BOOT["rtc_set_bootmode_flag() / get<br/>传递 Recovery / Fastboot / Normal 模式"]
    GPR --> TIME["rtc_set_start_time_ms()<br/>记录开机耗时统计基准"]
    GPR --> DRAM["rtc_set_dram_para()<br/>暂存 DRAM 参数物理地址供后续阶段使用"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_RTC`
- **DTS 绑定**：`dts/bindings/rtc/allwinner,sunxi-rtc.yaml`（`compatible = "allwinner,sunxi-rtc"`）
- **DT 读取器**：`dts/include/dt-compatible/rtc-dt.h`

## 核心 API 参考 (`include/drivers/rtc/rtc.h`)

| 函数签名 | 说明 |
| --- | --- |
| `void rtc_write_data(const sunxi_rtc_t *rtc, int index, uint32_t val)` | 向第 `index` 号 RTC GPR 写入 32 位数据 |
| `uint32_t rtc_read_data(const sunxi_rtc_t *rtc, int index)` | 读取第 `index` 号 RTC GPR 数据 |
| `void rtc_set_fel_flag(const sunxi_rtc_t *rtc)` | 写入全志 BROM 约定的 FEL 魔数，下次复位直接进入 FEL |
| `uint32_t rtc_probe_fel_flag(const sunxi_rtc_t *rtc)` / `void rtc_clear_fel_flag(const sunxi_rtc_t *rtc)` | 探测或清除 FEL 标志 |
| `void rtc_set_start_time_ms(const sunxi_rtc_t *rtc)` | 记录系统启动毫秒时间戳 |
| `void rtc_set_dram_para(const sunxi_rtc_t *rtc, uint32_t dram_para_addr)` | 保存 DRAM 参数表地址 |
| `int rtc_set_bootmode_flag(const sunxi_rtc_t *rtc, uint8_t flag)` / `int rtc_get_bootmode_flag(const sunxi_rtc_t *rtc)` | 设置或获取系统启动模式标志 |
