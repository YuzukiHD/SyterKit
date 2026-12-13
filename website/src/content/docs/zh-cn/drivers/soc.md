---
title: SoC 平台识别驱动
description: 轻量级 SoC 平台 ID 与版本寄存器标识读取接口
---

`drivers/soc/soc.c` 提供芯片平台标识读取接口，配合编译期设备树节点 `allwinner,soc` 向板级代码和通用驱动暴露统一的 SoC 平台 ID。

## 架构关系

```mermaid
flowchart LR
    DTS["board.dts: compatible = 'allwinner,soc'"] --> DTR["dts/include/dt-compatible/soc-dt.h"]
    DTR --> DRV["drivers/soc/soc.c"]
    DRV --> API["sunxi_soc_platform_id()"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/soc/soc.h>`、`<dt-compatible/soc-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_SOC`
- **DTS 绑定**：`dts/bindings/soc/allwinner,soc.yaml`（`compatible = "allwinner,soc"`）
- **DT 读取器**：`dts/include/dt-compatible/soc-dt.h`

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_soc_dt_read_alias(sunxi_soc_t *soc, const char *alias)` | `alias` `[in]`：`allwinner,soc` 节点别名。 | `soc` `[out]`：寄存器窗口基址与大小。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `uint32_t sunxi_soc_platform_id(void)` | 无（从编译期设备树读取 `allwinner,soc` 节点）。 | 返回版本寄存器高 16 位的平台标识，出错返回 `0`。 |

## 使用示例

```c
#include <drivers/soc/soc.h>
#include <log.h>

void print_platform_id(void)
{
	uint32_t id = sunxi_soc_platform_id();
	pr_info("SoC platform ID: 0x%04x\n", id);
}
```
