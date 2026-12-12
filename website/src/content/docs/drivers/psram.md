---
title: PSRAM 伪静态内存驱动
description: 全志 SIP/外置 SQPI 与 OPI PSRAM 控制器初始化、自动校准与容量探测 API
---

`drivers/psram/` 面向集成片上合封（SIP）或外置 PSRAM 的全志微控制器/视觉 SoC（如 `sun252iw1` / V861 与 `sun252iw2` / F101），负责 SQPI / OPI PSRAM 控制器与 PHY 初始化及容量探测。

## 架构与初始化流程

```mermaid
flowchart LR
    DTS["board.dts<br/>allwinner,sun252iw1-sqpi-psram<br/>allwinner,sunxi-psram"] --> DTR["psram-dt.h / psram-sqpi-dt.h"]
    DTR --> CORE["drivers/psram/psram.c<br/>sunxi_psram_init()"]
    CORE --> SOC["SoC 实现<br/>psram-sun252iw1.c / psram-sun252iw2.c"]
    SOC --> RET["返回有效 PSRAM 容量 (MB)"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_PSRAM`
- **DTS 绑定**：`dts/bindings/memory/allwinner,sun252iw1-sqpi-psram.yaml`（`allwinner,sun252iw1-sqpi-psram`、`allwinner,sunxi-psram`）
- **DT 读取器**：`dts/include/dt-compatible/psram-dt.h`、`psram-sqpi-dt.h`

## 核心 API 参考 (`include/drivers/psram/psram.h`)

| 函数签名 | 返回值 | 说明 |
| --- | --- | --- |
| `uint32_t sunxi_psram_init(sunxi_psram_t *psram)` | PSRAM 容量（MB），失败返回 `0` | 执行 PSRAM 时钟、控制器复位、模式寄存器配置与读写训练 |
| `uint32_t sunxi_get_psram_size(const sunxi_psram_t *psram)` | PSRAM 容量（MB） | 获取已初始化 PSRAM 设备的容量 |
