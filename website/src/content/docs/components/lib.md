---
title: 基础库 (ELF / FatFS / FDT / Malloc)
description: 详述 SyterKit lib/ 目录下的 ELF32/64 加载器、FatFS 文件系统、libfdt 与裸机内存管理 API
---

`lib/` 为 SyterKit 提供独立于宿主操作系统的裸机基础库集合。

## 模块结构图

```mermaid
flowchart LR
    LIB["lib/ 基础库"] --> ELF["lib/elf/<br/>ELF32 & ELF64 加载器<br/>支持 VA->PA 重映射"]
    LIB --> FAT["lib/fatfs/<br/>ChaN FatFS (FAT12/16/32/exFAT)<br/>对接 SD/MMC/UFS 块设备"]
    LIB --> FDT["lib/fdt/ + core/fdt_wrapper.c<br/>Linux DTB 运行时解析/修改/Overlay"]
    LIB --> STD["malloc.c / stdlib.c / string.c / ctype.c<br/>轻量级堆分配与 C 标准库子集"]
```

## 1. ELF32 / ELF64 加载器 (`include/lib/elf/elf_loader.h`)

广泛用于加载协处理器固件（E907/C906/HiFi4）以及 OpenSBI / TF-A / RTOS ELF 镜像，支持虚拟地址到物理地址（VA→PA）的段重映射：

| 函数签名 | 说明 |
| --- | --- |
| `phys_addr_t elf32_get_entry_addr(phys_addr_t base)` | 提取 ELF32 镜像入口地址 |
| `int load_elf32_image(phys_addr_t img_addr)` | 将 ELF32 各 `PT_LOAD` 段加载至目标物理地址 |
| `int load_elf32_image_remap(phys_addr_t img_addr, vaddr_map_t *map)` | 按 `vaddr_map_t` 地址映射表将 ELF32 虚拟地址重映射至物理内存加载 |
| `phys_addr_t elf64_get_entry_addr(phys_addr_t base)` | 提取 ELF64 镜像入口地址 |
| `int load_elf64_image(phys_addr_t img_addr)` | 加载 ELF64 镜像至物理内存 |

## 2. FatFS 文件系统 (`lib/fatfs/`, `include/lib/fatfs/`)

集成 ChaN FatFS（`f_mount`、`f_open`、`f_read`、`f_write`、`f_readdir`、`f_close`），通过 `diskio.c` 与 `media.h`（`sdmmc_initialize()`、`sdmmc_block_read()`）对接底层块设备驱动，支持引导阶段从 FAT 分区读取 `zImage`、`Image`、`.dtb` 与 `config.txt`。

## 3. 运行时 FDT 封装 (`lib/fdt/`, `include/fdt_wrapper.h`)

在标准 `libfdt` 之上，`core/fdt_wrapper.c` 提供了引导阶段常用的高层封装：

| 函数签名 | 说明 |
| --- | --- |
| `int fdt_print(unsigned char *working_fdt, const char *pathp, const char *prop, int depth)` | 按节点路径与深度格式化打印 DTB 内容（供 `fdt_cli` 使用） |
| `int fdt_parse_prop(char const **newval, int count, char *data, int *len)` | 解析字符串形式的属性值列表 |
| `int fdt_increase_size(void *fdt, int add_len)` | 扩展运行时 DTB 缓冲区大小以便注入 `bootargs` 或节点 |
| `int fdt_find_or_add_subnode(void *fdt, int parentoffset, const char *name)` | 查找或自动创建 DTB 子节点 |
| `int fdt_overlay_apply_verbose(void *fdt, void *fdto)` | 应用设备树覆盖层（`.dtbo`）并打印详细诊断信息 |

## 4. 堆分配与轻量 C 库 (`lib/malloc.c`, `string.c`, `stdlib.c`)

提供无 OS 依赖的 `malloc`/`free`/`calloc`/`realloc`、`memcpy`/`memset`/`memcmp`（在 `arch/` 下由汇编加速）及字符串转换函数。
