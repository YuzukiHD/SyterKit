---
title: Flashing & Booting
description: BROM boot media layout and flashing instructions for SD/eMMC, SPI Flash, and USB FEL
---

At power-on, the on-chip **BROM (Boot ROM)** probes external boot media in a fixed order, verifies the `eGON.BT0` header magic and 32-bit additive checksum, loads SyterKit into on-chip SRAM, and jumps to its entry point.

## BROM Boot Probe Flow

```mermaid
flowchart TD
    POR["Power-On Reset (POR)"] --> FELPin{"FEL button pressed or<br/>RTC FEL flag set?"}
    FELPin -- Yes --> USBFEL["Enter USB FEL Mode"]
    FELPin -- No --> SD["Probe SD0 / TF Card<br/>Offset 8 KiB (MBR) or 128 KiB (GPT)"]
    SD -- Valid --> RunSRAM["Load to SRAM &amp; Run SyterKit"]
    SD -- Fail --> SPI["Probe SPI NOR / SPI NAND<br/>Offset 0 / 64 KiB / 128 KiB"]
    SPI -- Valid --> RunSRAM
    SPI -- Fail --> EMMC["Probe eMMC / UFS<br/>Offset 8 KiB / 128 KiB"]
    EMMC -- Valid --> RunSRAM
    EMMC -- Fail --> USBFEL
```

## 1. Flashing to SD / eMMC

> **Warning**: Writing directly to a block device with `dd` overwrites target sectors. Verify `/dev/sdX` with `lsblk` before running `dd`.

### MBR Partition Table (BROM Offset 8 KiB)

```sh
sudo dd if=syter_boot_card.bin of=/dev/sdX bs=1024 seek=8 conv=fsync
```

### GPT Partition Table (Fallback Offset 128 KiB)

Because the GPT header and partition entries occupy the first 34 sectors (17 KiB), newer SoC BROMs support booting from a 128 KiB offset:

```sh
sudo dd if=syter_boot_card.bin of=/dev/sdX bs=1024 seek=128 conv=fsync
```

## 2. Flashing to SPI NOR / SPI NAND

BROM supports redundant boot copies on SPI Flash spaced at 64 KiB intervals. You can assemble and flash the image with [xfel](https://github.com/xboot/xfel):

```sh
# Assemble 3 redundant copies (64 KiB spacing = 32 * 2 KiB)
dd if=syter_boot_spi.bin of=spi.img bs=2k
dd if=syter_boot_spi.bin of=spi.img bs=2k seek=32
dd if=syter_boot_spi.bin of=spi.img bs=2k seek=64

# Flash to SPI NAND or SPI NOR over USB FEL
xfel spinand write 0 spi.img
# Or for SPI NOR:
xfel spinor write 0 spi.img
```

## 3. Direct Execution via USB FEL (Recommended for Debug)

Download `_fel.bin` directly into SRAM and execute it without erasing flash or swapping TF cards:

```sh
# Detect connected chip
xfel version

# Write image to the SRAM link address (e.g., 0x00028000) and execute
xfel write 0x00028000 hello_world_fel.bin
xfel exec 0x00028000
```

For **returnable eFEX images** (such as `sun55iw3_efex_defconfig`), the firmware restores BROM context and returns to FEL mode once execution finishes. The host can then read execution status from `efex_param_area` or load subsequent payloads into initialized DRAM via `xfel`.
