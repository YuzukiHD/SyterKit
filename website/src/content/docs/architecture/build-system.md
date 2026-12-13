---
title: Build System (Make & Kconfig)
description: Modular GNU Make scripts, Kconfig feature selection, and host build tools in SyterKit
---

The root `Makefile` includes modular build scripts under `scripts/` in a fixed order, providing a Linux Kernel-style Kconfig workflow and `O=` out-of-tree builds.

## Build Script Execution Order

```mermaid
flowchart LR
    M["Root Makefile"] --> C["Makefile.config<br/>Load Kconfig / .config"]
    C --> T["Makefile.target<br/>Derive ARCH / SOC / BOARD / CFLAGS"]
    T --> DT["Makefile.devicetree<br/>Collect selected drivers & run dt2c"]
    DT --> R["Makefile.rust<br/>(Optional) Build no_std Rust staticlib"]
    R --> P["Makefile.prepare<br/>Generate config.h & linker scripts (.ld)"]
    P --> I["Makefile.images<br/>Compile obj-y & link image variants"]
    I --> H["Makefile.host<br/>Build host tools such as mksunxi"]
```

## Module Responsibilities

| Script | Responsibility |
| --- | --- |
| `scripts/Makefile.config` | Builds host `conf` / `mconf` binaries and provides `*_defconfig`, `menuconfig`, `savedefconfig`, and `list-defconfigs` targets |
| `scripts/Makefile.target` | Derives the cross-compiler, compiler flags, and include search paths from `CONFIG_ARCH_ARM` / `CONFIG_ARCH_RISCV`, `CONFIG_SYS_SOC`, and `CONFIG_SYS_BOARD` |
| `scripts/Makefile.devicetree` | Collects enabled `drivers/` Kbuild objects into `selected-drivers` and runs `dt2c` to emit per-board `.obj/boards/<board>/dt2c/include/generated/fdt_generated.h` |
| `scripts/Makefile.rust` | Invokes Cargo to build a `no_std` static library and link it into the firmware when `CONFIG_RUST` is enabled |
| `scripts/Makefile.prepare` | Preprocesses `arch/*/syterkit.lds.S` into `link_fel.ld` and `link_bin.ld`, and generates `include/generated/config.h` |
| `scripts/Makefile.images` | Recursively collects `obj-y` across `core/`, `lib/`, `drivers/`, `components/`, and `boards/`, then compiles, links, runs `objcopy`, and packs each enabled app with `mksunxi` |
| `scripts/Makefile.host` | Builds host tools from `tools/mksunxi.c`, `bin2array.c`, `bin2asm.c`, and `mkbacktrace.c` |
| `scripts/Makefile.check` | Runs `utils/check-build-structure.sh` to validate build layout rules, Doxygen annotations, and Kconfig constraints |

## Host Utilities (`tools/`)

- **`mksunxi`**: Computes the 32-bit additive checksum for the `eGON.BT0` boot header and pads images to SD/eMMC (512-byte) or SPI Flash (8192-byte) alignment.
- **`bin2array` / `bin2asm`**: Converts binary payloads (such as coprocessor firmware, fonts, or splash logos) into C arrays or assembly `.incbin` objects.
- **`mkbacktrace`**: Extracts ELF symbol tables and injects them into images when full-symbol `CONFIG_BACKTRACE` is enabled, allowing exception dumps to print function names.
- **`dt2c`**: Compile-time device tree parser and C header generator.
