---
title: RemoteProc 异构多核驱动
description: 异构协处理器 (E907 / C906 / HiFi4 DSP / AR100 / A27L2) 固件加载、地址重映射、启停控制与 API 参考
---

`drivers/remoteproc/` 负责管理片上异构（AMP）协处理器（如 E907、E906、C906、HiFi4 DSP、AR100 和 A27L2），结合 [ELF 加载库](/zh-cn/components/lib/)将 ELF32、ELF64 或原始二进制固件载入目标内存，按需完成设备地址到主机地址映射、时钟与 SRAM 配置、启动向量写入（部分核经由 [RTC](/zh-cn/drivers/rtc/) 保存入口地址）及释放复位启动运行。

## 异构协处理器支持矩阵与架构图

```mermaid
flowchart TB
    APP["AMP 引导应用 (load_e907 / syter_amp)"] --> CORE["drivers/remoteproc/remoteproc.c<br/>通用加载/准备/启动流程"]
    CORE --> ELF["lib/elf/elf32.c<br/>ELF 段加载与 VA->PA 重映射"]
    CORE --> OPS["SoC 专有 sunxi_remoteproc_ops"]
    OPS --> S1["rproc-sun8iw21.c -> XuanTie E907"]
    OPS --> S2["rproc-sun8iw20.c -> HiFi4 DSP / XuanTie C906"]
    OPS --> S3["rproc-sun20iw1.c -> HiFi4 DSP"]
    OPS --> S4["rproc-sun300iw1.c -> Andes A27L2"]
    OPS --> S5["rproc-sun50iw10.c -> AR100 (OpenRISC)"]
    OPS --> S6["rproc-sun55iw3.c -> XuanTie E906"]
```

## 协处理器启动时序

```mermaid
flowchart LR
    A["sunxi_remoteproc_reset(&rproc)<br/>保持协处理器复位态"] --> B["sunxi_remoteproc_prepare(&rproc)<br/>打开时钟、SRAM 重映射与地址空间"]
    B --> C["sunxi_remoteproc_load() 或<br/>sunxi_remoteproc_load_buffer()<br/>解析 ELF/BIN 并刷出 D-Cache"]
    C --> D["sunxi_remoteproc_start(&rproc)<br/>写入复位向量并解除核心复位"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/remoteproc/remoteproc.h>`、`<dt-compatible/remoteproc-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_REMOTEPROC`、`CONFIG_DRIVER_REMOTEPROC_SUN8IW20_C906`
- **DTS 绑定**：`dts/bindings/remoteproc/allwinner,sunxi-remoteproc.yaml`
- **DT 读取器**：`dts/include/dt-compatible/remoteproc-dt.h`

## 接口说明

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_remoteproc_dt_read_alias(sunxi_remoteproc_t *rproc, const char *alias, sunxi_rtc_t *rtc)` | `alias` `[in]`：如 `"e907"`、`"e906"`；`rtc` `[in]`：将入口地址存于 RTC 的核需传入 RTC 实例，否则传 `NULL`。 | `rproc` `[out]`：填充固件区、地址映射、寄存器与 SoC `ops`。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int sunxi_remoteproc_reset(sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in,out]`。 | 成功返回 `DRIVER_OK`，失败返回负值。拉低远程核复位。 |
| `int sunxi_remoteproc_prepare(sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in,out]`。 | 成功返回 `DRIVER_OK`，失败返回负值。开启加载固件所需的时钟与内存。 |
| `int sunxi_remoteproc_load(sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in,out]`：固件镜像已预先放入 `remoteproc->firmware[i].load_address`。 | 将 ELF/Raw 段拷贝到目标内存并写入 `remoteproc->entry`。返回 `DRIVER_OK` 或负值。 |
| `int sunxi_remoteproc_load_buffer(sunxi_remoteproc_t *remoteproc, const void *firmware, size_t size)` | `remoteproc` `[in,out]`；`firmware` `[in]`：内存中的 ELF/Raw 镜像指针；`size` `[in]`：镜像字节数。 | 加载镜像并更新 `remoteproc->entry`。返回 `DRIVER_OK` 或负值。 |
| `int sunxi_remoteproc_start(sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in,out]`：已完成加载的实例。 | 成功返回 `DRIVER_OK`，失败返回负值。配置启动入口向量并释放核复位。 |
| `void sunxi_remoteproc_dump(const sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in]`。 | 无。打印协处理器寄存器与运行状态摘要。 |

## 使用示例

```c
#include <drivers/remoteproc/remoteproc.h>
#include <dt-compatible/remoteproc-dt.h>
#include <log.h>

int boot_coprocessor_demo(const void *elf_buf, size_t elf_size)
{
	static sunxi_remoteproc_t e907;

	if (sunxi_remoteproc_dt_read_alias(&e907, "e907", NULL) != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	if (sunxi_remoteproc_reset(&e907) != DRIVER_OK ||
	    sunxi_remoteproc_prepare(&e907) != DRIVER_OK ||
	    sunxi_remoteproc_load_buffer(&e907, elf_buf, elf_size) != DRIVER_OK) {
		pr_err("Remoteproc: prepare/load failed\n");
		return -1;
	}

	pr_info("Remoteproc: entry = 0x%lx\n", (unsigned long)e907.entry);
	if (sunxi_remoteproc_start(&e907) != DRIVER_OK)
		return -1;

	sunxi_remoteproc_dump(&e907);
	return DRIVER_OK;
}
```
