---
title: SoC 平台识别驱动
description: 轻量级全志 SoC 平台 ID 与芯片型号标识读取接口
---

`drivers/soc/soc.c` 提供极简的芯片平台标识抽象，配合编译期设备树节点 `allwinner,soc` 向板级代码与通用驱动暴露统一的 SoC 平台 ID。

## 架构关系

```mermaid
flowchart LR
    DTS["board.dts: compatible = 'allwinner,soc'"] --> DTR["dts/include/dt-compatible/soc-dt.h"]
    DTR --> DRV["drivers/soc/soc.c"]
    DRV --> API["sunxi_soc_platform_id()"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_SOC`
- **DTS 绑定**：`dts/bindings/soc/allwinner,soc.yaml`（`compatible = "allwinner,soc"`）
- **DT 读取器**：`dts/include/dt-compatible/soc-dt.h`

## 核心 API 参考 (`include/drivers/soc/soc.h`)

| 函数签名 | 说明 |
| --- | --- |
| `uint32_t sunxi_soc_platform_id(void)` | 返回当前运行的 SoC 平台标识 ID |
