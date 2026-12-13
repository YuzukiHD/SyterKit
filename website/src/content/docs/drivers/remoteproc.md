---
title: RemoteProc (Coprocessors)
description: Heterogeneous companion core (E907 / C906 / HiFi4 DSP / AR100 / A27L2) ELF/raw firmware loading, address remapping, API reference, and usage example
---

`drivers/remoteproc/` manages heterogeneous AMP companion cores (such as E907, E906, C906, HiFi4 DSP, AR100, and A27L2). It loads ELF32, ELF64, or raw binary firmware via [the ELF loader library](/components/lib/) with optional device-to-host address translation, prepares clocks and SRAM windows, programs boot vectors (optionally via [RTC](/drivers/rtc/)), and releases the companion core from reset.

## Architecture & Supported Coprocessors

```mermaid
flowchart TB
    APP["AMP Boot Apps (load_e907 / syter_amp)"] --> CORE["drivers/remoteproc/remoteproc.c<br/>Generic load / prepare / start lifecycle"]
    CORE --> ELF["lib/elf/elf32.c<br/>ELF segment loading & VA->PA remapping"]
    CORE --> OPS["SoC-specific sunxi_remoteproc_ops"]
    OPS --> S1["rproc-sun8iw21.c -> XuanTie E907"]
    OPS --> S2["rproc-sun8iw20.c -> HiFi4 DSP / XuanTie C906"]
    OPS --> S3["rproc-sun20iw1.c -> HiFi4 DSP"]
    OPS --> S4["rproc-sun300iw1.c -> Andes A27L2"]
    OPS --> S5["rproc-sun50iw10.c -> AR100 (OpenRISC)"]
    OPS --> S6["rproc-sun55iw3.c -> XuanTie E906"]
```

## Coprocessor Startup Sequence

```mermaid
flowchart LR
    A["sunxi_remoteproc_reset(&rproc)<br/>Hold remote core in reset"] --> B["sunxi_remoteproc_prepare(&rproc)<br/>Enable clocks, SRAM remap & windows"]
    B --> C["sunxi_remoteproc_load() or<br/>sunxi_remoteproc_load_buffer()<br/>Load ELF/BIN & flush D-Cache"]
    C --> D["sunxi_remoteproc_start(&rproc)<br/>Program entry vector & release reset"]
```

## Headers, Kconfig & DTS Binding

- **Headers**: `<drivers/remoteproc/remoteproc.h>`, `<dt-compatible/remoteproc-dt.h>`
- **Kconfig**: `CONFIG_DRIVER_REMOTEPROC`, `CONFIG_DRIVER_REMOTEPROC_SUN8IW20_C906`
- **DTS Binding**: `dts/bindings/remoteproc/allwinner,sunxi-remoteproc.yaml`
- **DT Reader**: `dts/include/dt-compatible/remoteproc-dt.h`

## API Reference

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_remoteproc_dt_read_alias(sunxi_remoteproc_t *rproc, const char *alias, sunxi_rtc_t *rtc)` | `alias` `[in]`: e.g. `"e907"`, `"e906"`; `rtc` `[in]`: optional RTC instance for cores that store boot vectors in RTC (or `NULL`). | `rproc` `[out]`: firmware regions, address maps, registers, and SoC `ops`. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int sunxi_remoteproc_reset(sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in,out]`: instance. | `DRIVER_OK` on success, negative on error. Asserts reset on the remote core. |
| `int sunxi_remoteproc_prepare(sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in,out]`: instance. | `DRIVER_OK` on success, negative on error. Enables clocks/memories needed before loading firmware. |
| `int sunxi_remoteproc_load(sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in,out]`: instance whose firmware image was already placed at `remoteproc->firmware[i].load_address`. | Parses ELF/raw segments into target memory, sets `remoteproc->entry`. Returns `DRIVER_OK` or negative. |
| `int sunxi_remoteproc_load_buffer(sunxi_remoteproc_t *remoteproc, const void *firmware, size_t size)` | `remoteproc` `[in,out]`; `firmware` `[in]`: pointer to ELF/raw image in memory; `size` `[in]`: byte size. | Loads image and updates `remoteproc->entry`. Returns `DRIVER_OK` or negative. |
| `int sunxi_remoteproc_start(sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in,out]`: loaded instance. | `DRIVER_OK` on success, negative on error. Sets entry vector and releases core from reset. |
| `void sunxi_remoteproc_dump(const sunxi_remoteproc_t *remoteproc)` | `remoteproc` `[in]`. | None. Logs remote core register and state summary. |

## Usage Example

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
