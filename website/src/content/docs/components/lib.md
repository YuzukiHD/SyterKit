---
title: Base Libraries (ELF / FatFS / FDT / Malloc)
description: ELF32/64 loaders, FatFS filesystem, libfdt wrappers, and bare-metal memory allocation APIs in SyterKit lib/
---

`lib/` provides OS-independent bare-metal base libraries for SyterKit.

## Module Structure

```mermaid
flowchart LR
    LIB["lib/ Base Libraries"] --> ELF["lib/elf/<br/>ELF32 & ELF64 Loaders<br/>VA->PA remapping support"]
    LIB --> FAT["lib/fatfs/<br/>ChaN FatFS (FAT12/16/32/exFAT)<br/>SD/MMC/UFS block device backend"]
    LIB --> FDT["lib/fdt/ + core/fdt_wrapper.c<br/>Runtime Linux DTB parse/modify/overlay"]
    LIB --> STD["malloc.c / stdlib.c / string.c / ctype.c<br/>Lightweight heap allocator & C stdlib subset"]
```

## 1. ELF32 / ELF64 Loader (`include/lib/elf/elf_loader.h`)

Used to load coprocessor firmware (E907/C906/HiFi4) as well as OpenSBI, TF-A, and RTOS ELF images, with support for virtual-to-physical (VA→PA) segment remapping:

| Function Signature | Description |
| --- | --- |
| `phys_addr_t elf32_get_entry_addr(phys_addr_t base)` | Extracts the entry address from an ELF32 image |
| `int load_elf32_image(phys_addr_t img_addr)` | Loads ELF32 `PT_LOAD` segments to their target physical addresses |
| `int load_elf32_image_remap(phys_addr_t img_addr, vaddr_map_t *map)` | Loads an ELF32 image while remapping virtual addresses to physical memory via `vaddr_map_t` |
| `phys_addr_t elf64_get_entry_addr(phys_addr_t base)` | Extracts the entry address from an ELF64 image |
| `int load_elf64_image(phys_addr_t img_addr)` | Loads an ELF64 image into physical memory |

## 2. FatFS Filesystem (`lib/fatfs/`, `include/lib/fatfs/`)

Integrates ChaN FatFS (`f_mount`, `f_open`, `f_read`, `f_write`, `f_readdir`, `f_close`) backed by low-level block device drivers through `diskio.c` and `media.h` (`sdmmc_initialize()`, `sdmmc_block_read()`). Supports loading `zImage`, `Image`, `.dtb`, and `config.txt` from FAT partitions during boot.

## 3. Runtime FDT Wrapper (`lib/fdt/`, `include/fdt_wrapper.h`)

Built on top of standard `libfdt`, `core/fdt_wrapper.c` provides higher-level helpers commonly needed at boot time:

| Function Signature | Description |
| --- | --- |
| `int fdt_print(unsigned char *working_fdt, const char *pathp, const char *prop, int depth)` | Formats and prints DTB contents by node path and depth (used by `fdt_cli`) |
| `int fdt_parse_prop(char const **newval, int count, char *data, int *len)` | Parses string-formatted property value lists |
| `int fdt_increase_size(void *fdt, int add_len)` | Expands the runtime DTB buffer size for injecting `bootargs` or new nodes |
| `int fdt_find_or_add_subnode(void *fdt, int parentoffset, const char *name)` | Finds an existing DTB subnode or creates it if absent |
| `int fdt_overlay_apply_verbose(void *fdt, void *fdto)` | Applies a Device Tree overlay (`.dtbo`) and prints diagnostic output |

## 4. Heap Allocator & Lightweight C Library (`lib/malloc.c`, `string.c`, `stdlib.c`)

Provides OS-free `malloc`/`free`/`calloc`/`realloc`, `memcpy`/`memset`/`memcmp` (with assembly-accelerated implementations under `arch/`), and string conversion utilities.
