---
title: Kernel Image Loader
description: Header validation and entry-point resolution for Linux zImage, U-Boot uImage, and Android bImage kernels
---

`core/image/` provides lightweight kernel image header validation and entry-point parsing for boot applications such as `syter_boot`, allowing them to resolve the jump address after loading a kernel image from SD/eMMC, SPI Flash, or UFS into DRAM.

## Image Parsing Flow

```mermaid
flowchart TD
    LOAD["Read kernel image from storage to DRAM addr"] --> TYPE{"Identify image format"}
    TYPE -- "Linux zImage" --> ZIMG["zImage_loader(addr, &entry)<br/>Verify magic 0x016f2818 at offset 0x24"]
    TYPE -- "Legacy U-Boot uImage" --> UIMG["uImage_loader(addr, &entry)<br/>Skip 64-byte uImage header"]
    TYPE -- "Android bImage" --> BIMG["bImage_loader(addr, &entry)<br/>(Reserved stub, currently returns -1)"]
    ZIMG -- "Returns 0" --> JUMP["Disable Cache/MMU and jump to entry with DTB"]
    UIMG -- "Returns 1" --> JUMP
```

## Core Structure & API (`include/image/image_loader.h`)

```c
#define LINUX_ZIMAGE_MAGIC 0x016f2818

typedef struct {
    uint32_t code[9];
    uint32_t magic;
    uint32_t start;
    uint32_t end;
} linux_zimage_header_t;
```

| Function Signature | Return Value | Description |
| --- | --- | --- |
| `int zImage_loader(uint8_t *addr, uint32_t *entry)` | `0` on success / `-1` on invalid magic | Validates the ARM Linux `zImage` header magic and resolves the kernel entry address |
| `int uImage_loader(uint8_t *addr, uint32_t *entry)` | `1` | Skips the 64-byte legacy U-Boot header and returns the payload start address |
| `int bImage_loader(uint8_t *addr, uint32_t *entry)` | `-1` | Placeholder interface for Android boot image parsing (not yet implemented) |
