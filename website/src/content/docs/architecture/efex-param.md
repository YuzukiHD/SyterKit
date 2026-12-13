---
title: eFEX Runtime Parameter Area (ABI v1)
description: 4 KiB parameter area layout, key encoding, and host interaction protocol for returnable eFEX firmware
---

During USB FEL flashing, the host typically loads a temporary initialization image (such as `sun55iw3_efex_defconfig`) to bring up PMU power rails and calibrate DRAM before returning control to BROM. To let a single SoC-level eFEX binary adapt to different boards (different UART pins, voltage rails, and DDR parameters), SyterKit defines the **eFEX Runtime Parameter Area (ABI v1, `include/efex.h`)**.

## Host-Target Interaction

```mermaid
sequenceDiagram
    participant Host as Host Tool (xfel / Flasher)
    participant Img as eFEX Image (with 4 KiB Param Area)
    participant Target as Target SoC (SyterKit eFEX)

    Host->>Img: Read efex_param_desc ("SKEP") at offset +0x30 for area address & size
    Host->>Img: Write efex_param_hdr ("SKPA") and {key, value} entries
    Host->>Target: Download image (or overwrite param area) via FEL and run exec
    Target->>Target: efex_param_load() verifies magic & checksum, applies entries, sets APPLIED
    Target->>Target: Initialize UART / PMU / DRAM / PSRAM
    Target->>Target: Write result entries (OUTPUT flag) & status="DONE", restore context to BROM
    Host->>Target: Read back param area via FEL to check status and outputs (e.g., DRAM size)
```

## Memory Layout & Core Structures

- **Descriptor location**: Placed at offset `+0x30` in the eGON boot header (16-byte `struct efex_param_desc`, magic `"SKEP"`), pointing to a 4096-byte-aligned `struct efex_param_area`.
- **Header (`struct efex_param_hdr`, 32 bytes)**: Contains magic `0x41504b53` (`"SKPA"`), version `1`, entry `count`, `capacity` (up to 508 entries), 32-bit `checksum`, target `status` (`DONE`/`FAIL`/`BADP`), and the `main()` return code `ret`.
- **Key encoding (32-bit `key`)**:
  - `bit[31]`: `EFEX_PARAM_APPLIED` (input entry applied by target)
  - `bit[30]`: `EFEX_PARAM_OUTPUT` (output entry written back by target)
  - `bit[29:24]`: `group` ID
  - `bit[23:8]`: field ID or PMU index
  - `bit[7:0]`: array index or power rail index

## Parameter Groups

| Group Macro | ID | Covered Settings |
| --- | --- | --- |
| `EFEX_PARAM_GROUP_UART` | `0x01` | Base address, baud rate, TX/RX pins and mux, clock gate/reset, data/stop/parity bits |
| `EFEX_PARAM_GROUP_PMU_TWI` | `0x02` | PMU I2C/TWI controller base, speed, SCL/SDA pins, and clock gate |
| `EFEX_PARAM_GROUP_PMU_RAIL` | `0x03` | Target voltage (mV) for a given PMU index and power rail index |
| `EFEX_PARAM_GROUP_DRAM` | `0x04` | 32-word DRAM parameter array, base, size, and `MEM_SIZE_MB` output field |
| `EFEX_PARAM_GROUP_PSRAM` | `0x05` | PSRAM parameter array, base, size, and detected capacity output |
| `EFEX_PARAM_GROUP_APP` | `0x3f` | 24-bit application-defined extension keys `EFEX_PARAM_APP(n)` |
