---
title: SID 安全 ID / eFuse 驱动
description: Security ID (SID) 芯片唯一序列号、芯片封装 MarkID 与一次性可编程 eFuse 读写 API
---

`drivers/sid/` 实现了 Security ID（SID / eFuse）控制器驱动，内置 18 款以上 SoC 平台的偏移适配（`drivers/sid/platform/sid-sun*.c`），用于读取芯片唯一 ChipID、芯片版本/子型号（Bonding/MarkID）、热敏校准值以及安全启动相关 eFuse 区域。

## 架构图

```mermaid
flowchart LR
    APP["应用 (read_chipsid / read_chip_efuse / DRAM校准)"] --> CORE["drivers/sid/sid.c<br/>sunxi_efuse_read / sram_read / write / dump"]
    CORE --> PLAT["drivers/sid/platform/sid-platform.c<br/>+ 对应 SoC sid-sun*.c"]
    PLAT --> HW["SID SRAM 镜像区 (只读高速) &<br/>SID 控制寄存器 (PRCTL / RDKEY)"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/sid/sid.h>`、`<dt-compatible/sid-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_SID`
- **DTS 绑定**：`dts/bindings/soc/allwinner,sunxi-sid.yaml`（`compatible = "allwinner,sunxi-sid"`）
- **DT 读取器**：`dts/include/dt-compatible/sid-dt.h`

## API 参考

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_sid_dt_read_alias(sunxi_sid_t *sid, const char *alias)` | `alias` `[in]`：如 `"sid0"`。 | `sid` `[out]`：填充 SID 基址、SRAM 镜像基址及高压开关寄存器。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `uint32_t sunxi_efuse_sram_read(const sunxi_sid_t *sid, uint32_t offset)` | `sid` `[in]`：SID 实例；`offset` `[in]`：SRAM 镜像中的 4 字节对齐偏移。 | 返回 32 位镜像字；实例或偏移无效时返回 `0`。 |
| `uint32_t sunxi_efuse_read(const sunxi_sid_t *sid, uint32_t offset)` | `sid` `[in]`：SID 实例；`offset` `[in]`：eFuse 字节偏移。 | 通过硬件读密钥序列直接读取并返回 32 位字。 |
| `int sunxi_efuse_write(const sunxi_sid_t *sid, uint32_t offset, uint32_t value)` | `sid` `[in]`：SID 实例；`offset` `[in]`：eFuse 字节偏移；`value` `[in]`：待烧录的 32 位值（**不可逆 OTP 操作**）。 | 成功返回 `0`，参数非法或烧录失败返回负值。 |
| `void sunxi_efuse_dump(const sunxi_sid_t *sid)` | `sid` `[in]`：SID 实例。 | 无。向控制台打印 SRAM 镜像内容，不触发硬件 eFuse 读指令。 |

## 使用示例

```c
#include <drivers/sid/sid.h>
#include <dt-compatible/sid-dt.h>
#include <log.h>

int sid_read_chipid_demo(void)
{
	sunxi_sid_t sid;
	if (sunxi_sid_dt_read_alias(&sid, "sid0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	uint32_t chipid0 = sunxi_efuse_sram_read(&sid, 0x00);
	uint32_t chipid1 = sunxi_efuse_read(&sid, 0x04);
	pr_info("SID: chipid = %08x %08x\n", chipid0, chipid1);

	sunxi_efuse_dump(&sid);
	return DRIVER_OK;
}
```
