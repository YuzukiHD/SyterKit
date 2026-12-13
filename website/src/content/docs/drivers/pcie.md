---
title: PCIe (RC / EP / PHY)
description: DesignWare Core PCIe Root Complex, Endpoint, SerDes PHY, iATU address translation, LTSSM link training, API reference, and usage example
---

`drivers/pcie/` provides a modular DesignWare Core PCIe driver stack (for PCIe-equipped SoCs such as `sun55iw6`), split into **Core**, **PHY**, **Controller (DBI / APP / iATU / LTSSM)**, **Root Complex (RC)**, and **Endpoint (EP)** layers.

## Modular Architecture

```mermaid
flowchart TB
    APP["Application (RC Enumeration / EP Emulation)"] --> CORE["pcie-core.c<br/>pcie_init() / pcie_init_dt() / pcie_wait_for_link()"]
    CORE --> RC["pcie-rc (Root Complex)<br/>CONFIG_DRIVER_PCIE_RC<br/>Config Space Access / Enumeration"]
    CORE --> EP["pcie-ep (Endpoint)<br/>CONFIG_DRIVER_PCIE_EP<br/>BAR Setup / Header Init / MSI"]
    RC --> CTRL["pcie-controller (DWC)<br/>DBI / APP / iATU Outbound & Inbound / LTSSM"]
    EP --> CTRL
    CORE --> PHY["pcie-phy (SerDes / Combo PHY)<br/>Refclk / Lane Reset / Link Speed"]
```

## Link Bring-Up Flow (LTSSM)

```mermaid
flowchart LR
    A["pcie_platform_power_on()<br/>Power domain & refclk enable"] --> B["pcie_phy_init()<br/>Initialize SerDes PHY"]
    B --> C["pcie_controller_set_mode(RC/EP)<br/>Configure mode, BARs & iATU"]
    C --> D["pcie_controller_ltssm(ctrl, true)<br/>Start hardware LTSSM"]
    D --> E["pcie_wait_for_link(pcie, timeout_us)<br/>Wait for Link Up (Gen1/Gen2/Gen3)"]
    E --> F["RC scans config space /<br/>EP serves host BAR transactions"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/pcie/pcie.h>`, `<drivers/pcie/rc/pcie-rc.h>`, `<drivers/pcie/ep/pcie-ep.h>`, `<drivers/pcie/controller/pcie-controller.h>`, `<dt-compatible/pcie-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_PCIE`, `CONFIG_DRIVER_PCIE_RC`, `CONFIG_DRIVER_PCIE_EP`
- **DTS Binding**: `dts/bindings/pcie/allwinner,sun55iw6-pcie.yaml` (`allwinner,sun55iw6-pcie-rc` / `allwinner,sun55iw6-pcie-ep`)
- **DT Reader**: `dts/include/dt-compatible/pcie-dt.h`

## Error Codes (`pcie-controller.h`)

`PCIE_OK` (`0`), `PCIE_ERR_INVALID` (`-1`), `PCIE_ERR_TIMEOUT` (`-2`), `PCIE_ERR_UNSUPPORTED` (`-3`), `PCIE_ERR_NO_DEVICE` (`-4`), `PCIE_ERR_IO` (`-5`).

## API Reference

### Top-Level & Root Complex Interfaces (`pcie.h`, `pcie-rc.h`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_pcie_dt_read_alias(struct pcie_config *config, const char *alias)` | `alias` `[in]`: e.g. `"pcie0"`. | `config` `[out]`: controller, PHY, address windows, and reset GPIO. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `void pcie_rc_config_default(struct pcie_rc_config *config)` | None. | `config` `[out]`: bus `0/1/255`, IO/MEM/Master enabled. |
| `int pcie_rc_init(struct pcie *pcie, const struct pcie_config *config, const struct pcie_rc_config *rc_config)` | `config` `[in]`: hardware config; `rc_config` `[in]`: bus/command setup (or `NULL` for defaults). | `pcie` `[out]`: initialized Root Complex instance. Returns `PCIE_OK` or `PCIE_ERR_*`. |
| `int pcie_rc_init_dt(struct pcie *pcie, int node, const struct pcie_rc_config *rc_config)` | `node` `[in]`: DT node offset; `rc_config` `[in]`. | `pcie` `[out]`. Returns `PCIE_OK` or `PCIE_ERR_*`. |
| `int pcie_rc_start(struct pcie *pcie, uint32_t timeout_us)` / `int pcie_rc_stop(struct pcie *pcie)` | `pcie` `[in,out]`; `timeout_us` `[in]`: link-up wait timeout in microseconds. | `PCIE_OK` on link up (or stop), `PCIE_ERR_TIMEOUT` if no link. |
| `bool pcie_rc_link_up(struct pcie *pcie)` | `pcie` `[in]`. | `true` if link is active, `false` otherwise. |
| `int pcie_rc_read_config(struct pcie *pcie, uint32_t bdf, uint32_t offset, uint8_t size, uint32_t *value)` | `pcie` `[in]`; `bdf` `[in]`: `PCIE_BDF(bus, dev, fn)`; `offset` `[in]`: config offset; `size` `[in]`: `1`, `2`, or `4` bytes. | `value` `[out]`: read register value. Returns `PCIE_OK` or `PCIE_ERR_*`. |
| `int pcie_rc_write_config(struct pcie *pcie, uint32_t bdf, uint32_t offset, uint8_t size, uint32_t value)` | Same as read, with `value` `[in]` to write. | `PCIE_OK` or `PCIE_ERR_*`. |
| `int pcie_rc_program_outbound(struct pcie *pcie, uint8_t index, enum pcie_atu_type type, uint64_t cpu_addr, uint64_t pci_addr, uint64_t size)` | `index` `[in]`: outbound iATU window; `type` `[in]`: `PCIE_ATU_TYPE_MEM` / `IO` / `CFG0` / `CFG1`; `cpu_addr`, `pci_addr`, `size` `[in]`. | `PCIE_OK` or `PCIE_ERR_*`. |
| `void pcie_exit(struct pcie *pcie)` | `pcie` `[in,out]`. | None. Shuts down controller and PHY. |

### Endpoint Interfaces (`pcie-ep.h`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int pcie_ep_init(struct pcie *pcie, const struct pcie_config *config)` / `pcie_ep_init_dt(pcie, node)` | `config` `[in]` or DT `node`. | `pcie` `[out]`: initialized Endpoint instance. Returns `PCIE_OK` or `PCIE_ERR_*`. |
| `int pcie_ep_write_header(struct pcie *pcie, uint8_t function, const struct pcie_ep_header *header)` | `function` `[in]`: PF index; `header` `[in]`: vendor/device/class/subsystem IDs. | `PCIE_OK` or `PCIE_ERR_*`. |
| `int pcie_ep_set_bar(struct pcie *pcie, uint8_t function, const struct pcie_ep_bar *bar)` / `pcie_ep_clear_bar(...)` | `function` `[in]`; `bar` `[in]`: BAR index, backing `phys_addr`, `size`, flags (`PCIE_EP_BAR_64BIT`, `PCIE_EP_BAR_PREFETCHABLE`). | `PCIE_OK` or `PCIE_ERR_*`. |
| `int pcie_ep_program_inbound(...)` / `pcie_ep_program_outbound(...)` | `function`, `index`, `type`, `local_addr`, `pci_addr`, `size`. | `PCIE_OK` or `PCIE_ERR_*`. |
| `int pcie_ep_configure_msi(struct pcie *pcie, uint8_t function, uint8_t multiple_message_capable)` | `function` `[in]`; `multiple_message_capable` `[in]`: log2 of MSI vectors (`0..5`). | `PCIE_OK` or `PCIE_ERR_*`. |
| `int pcie_ep_start(struct pcie *pcie)` / `pcie_ep_stop(struct pcie *pcie)` / `bool pcie_ep_link_up(struct pcie *pcie)` | `pcie` `[in,out]`. | Enables/disables LTSSM; returns `PCIE_OK` or `bool`. |

## Usage Example (Root Complex Enumeration)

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

	/* Wait up to 200 ms for link training */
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
