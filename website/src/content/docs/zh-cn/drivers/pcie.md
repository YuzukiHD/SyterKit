---
title: PCIe 控制器驱动 (RC / EP / PHY)
description: DesignWare Core PCIe Root Complex、Endpoint、SerDes PHY、iATU 地址映射、链路训练与 API 参考
---

`drivers/pcie/` 面向带 PCIe 接口的 SoC（如 `sun55iw6`）提供模块化 DesignWare Core PCIe 驱动栈，划分为 **Core 核心层**、**PHY 物理层**、**Controller 控制器层（DBI / APP / iATU / LTSSM）**、**RC（Root Complex）层** 与 **EP（Endpoint）层**。

## 模块分层架构图

```mermaid
flowchart TB
    APP["应用层 (RC 枚举 / EP 设备仿真)"] --> CORE["pcie-core.c<br/>pcie_init() / pcie_init_dt() / pcie_wait_for_link()"]
    CORE --> RC["pcie-rc (Root Complex)<br/>CONFIG_DRIVER_PCIE_RC<br/>配置空间访问 / 枚举"]
    CORE --> EP["pcie-ep (Endpoint)<br/>CONFIG_DRIVER_PCIE_EP<br/>BAR 配置 / Header 初始化 / MSI"]
    RC --> CTRL["pcie-controller (DWC)<br/>DBI / APP / iATU Outbound & Inbound / LTSSM"]
    EP --> CTRL
    CORE --> PHY["pcie-phy (SerDes / Combo PHY)<br/>参考时钟 / Lane 复位 / 链路速率"]
```

## 链路建立流程 (LTSSM)

```mermaid
flowchart LR
    A["pcie_platform_power_on()<br/>上电与参考时钟使能"] --> B["pcie_phy_init()<br/>初始化高速 SerDes PHY"]
    B --> C["pcie_controller_set_mode(RC/EP)<br/>配置工作模式与 BAR/iATU"]
    C --> D["pcie_controller_ltssm(ctrl, true)<br/>启动硬件链路训练状态机"]
    D --> E["pcie_wait_for_link(pcie, timeout_us)<br/>等待 Link Up (Gen1/Gen2/Gen3)"]
    E --> F["RC 扫描总线配置空间 /<br/>EP 响应主机 BAR 访问"]
```

## 头文件、Kconfig 与 DTS 绑定

- **头文件**：`<drivers/pcie/pcie.h>`、`<drivers/pcie/rc/pcie-rc.h>`、`<drivers/pcie/ep/pcie-ep.h>`、`<drivers/pcie/controller/pcie-controller.h>`、`<dt-compatible/pcie-dt.h>`
- **Kconfig**：`CONFIG_DRIVER_PCIE`、`CONFIG_DRIVER_PCIE_RC`、`CONFIG_DRIVER_PCIE_EP`
- **DTS 绑定**：`dts/bindings/pcie/allwinner,sun55iw6-pcie.yaml`（`allwinner,sun55iw6-pcie-rc` / `allwinner,sun55iw6-pcie-ep`）
- **DT 读取器**：`dts/include/dt-compatible/pcie-dt.h`

## 错误码（`pcie-controller.h`）

`PCIE_OK`（`0`）、`PCIE_ERR_INVALID`（`-1`）、`PCIE_ERR_TIMEOUT`（`-2`）、`PCIE_ERR_UNSUPPORTED`（`-3`）、`PCIE_ERR_NO_DEVICE`（`-4`）、`PCIE_ERR_IO`（`-5`）。

## 接口说明

### 顶层与 Root Complex 接口（`pcie.h`、`pcie-rc.h`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_pcie_dt_read_alias(struct pcie_config *config, const char *alias)` | `alias` `[in]`：如 `"pcie0"`。 | `config` `[out]`：填充控制器、PHY、地址窗口与复位引脚。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `void pcie_rc_config_default(struct pcie_rc_config *config)` | 无。 | `config` `[out]`：默认配置总线 `0/1/255`，开启 IO/MEM/Master。 |
| `int pcie_rc_init(struct pcie *pcie, const struct pcie_config *config, const struct pcie_rc_config *rc_config)` | `config` `[in]`：硬件配置；`rc_config` `[in]`：总线与命令配置（传 `NULL` 使用默认值）。 | `pcie` `[out]`：初始化后的 Root Complex 实例。返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `int pcie_rc_init_dt(struct pcie *pcie, int node, const struct pcie_rc_config *rc_config)` | `node` `[in]`：设备树节点偏移；`rc_config` `[in]`。 | `pcie` `[out]`。返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `int pcie_rc_start(struct pcie *pcie, uint32_t timeout_us)` / `int pcie_rc_stop(struct pcie *pcie)` | `pcie` `[in,out]`；`timeout_us` `[in]`：建链等待超时（微秒）。 | 建链成功（或停止成功）返回 `PCIE_OK`，超时返回 `PCIE_ERR_TIMEOUT`。 |
| `bool pcie_rc_link_up(struct pcie *pcie)` | `pcie` `[in]`。 | 链路激活返回 `true`，否则返回 `false`。 |
| `int pcie_rc_read_config(struct pcie *pcie, uint32_t bdf, uint32_t offset, uint8_t size, uint32_t *value)` | `pcie` `[in]`；`bdf` `[in]`：`PCIE_BDF(bus, dev, fn)`；`offset` `[in]`：配置空间偏移；`size` `[in]`：`1`、`2` 或 `4` 字节。 | `value` `[out]`：读回值。返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `int pcie_rc_write_config(struct pcie *pcie, uint32_t bdf, uint32_t offset, uint8_t size, uint32_t value)` | 同读接口，`value` `[in]` 为写入值。 | 返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `int pcie_rc_program_outbound(struct pcie *pcie, uint8_t index, enum pcie_atu_type type, uint64_t cpu_addr, uint64_t pci_addr, uint64_t size)` | `index` `[in]`：Outbound iATU 窗口号；`type` `[in]`：`PCIE_ATU_TYPE_MEM` / `IO` / `CFG0` / `CFG1`；`cpu_addr`、`pci_addr`、`size` `[in]`。 | 返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `void pcie_exit(struct pcie *pcie)` | `pcie` `[in,out]`。 | 无。关闭控制器与 PHY。 |

### Endpoint 接口（`pcie-ep.h`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int pcie_ep_init(struct pcie *pcie, const struct pcie_config *config)` / `pcie_ep_init_dt(pcie, node)` | `config` `[in]` 或设备树 `node`。 | `pcie` `[out]`：初始化后的 Endpoint 实例。返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `int pcie_ep_write_header(struct pcie *pcie, uint8_t function, const struct pcie_ep_header *header)` | `function` `[in]`：PF 编号；`header` `[in]`：Vendor/Device/Class/Subsystem ID。 | 返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `int pcie_ep_set_bar(struct pcie *pcie, uint8_t function, const struct pcie_ep_bar *bar)` / `pcie_ep_clear_bar(...)` | `function` `[in]`；`bar` `[in]`：BAR 编号、后端 `phys_addr`、`size` 与标志（`PCIE_EP_BAR_64BIT`、`PCIE_EP_BAR_PREFETCHABLE`）。 | 返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `int pcie_ep_program_inbound(...)` / `pcie_ep_program_outbound(...)` | `function`、`index`、`type`、`local_addr`、`pci_addr`、`size`。 | 返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `int pcie_ep_configure_msi(struct pcie *pcie, uint8_t function, uint8_t multiple_message_capable)` | `function` `[in]`；`multiple_message_capable` `[in]`：MSI 向量数对数（`0..5`）。 | 返回 `PCIE_OK` 或 `PCIE_ERR_*`。 |
| `int pcie_ep_start(struct pcie *pcie)` / `pcie_ep_stop(struct pcie *pcie)` / `bool pcie_ep_link_up(struct pcie *pcie)` | `pcie` `[in,out]`。 | 开启或停止 LTSSM；返回 `PCIE_OK` 或 `bool`。 |

## 使用示例（Root Complex 枚举）

```c
#include <drivers/pcie/rc/pcie-rc.h>
#include <dt-compatible/pcie-dt.h>
#include <log.h>

int pcie_rc_probe_demo(void)
{
	static struct pcie pcie;
	struct pcie_config cfg;
	struct pcie_rc_config rc_cfg;

	if (sunxi_pcie_dt_read_alias(&cfg, "pcie0") != DRIVER_OK)
		return DRIVER_ERROR_INVALID;

	pcie_rc_config_default(&rc_cfg);
	if (pcie_rc_init(&pcie, &cfg, &rc_cfg) != PCIE_OK)
		return -1;

	/* 最多等待 200 ms 完成建链训练 */
	if (pcie_rc_start(&pcie, 200000) != PCIE_OK) {
		pr_err("PCIe: link training timeout\n");
		pcie_exit(&pcie);
		return -1;
	}

	uint32_t vid_did = 0;
	if (pcie_rc_read_config(&pcie, PCIE_BDF(1, 0, 0), PCIE_CFG_VENDOR_ID, 4, &vid_did) == PCIE_OK)
		pr_info("PCIe EP 01:00.0 VID=0x%04x DID=0x%04x\n", vid_did & 0xffffU, vid_did >> 16);

	return DRIVER_OK;
}
```
