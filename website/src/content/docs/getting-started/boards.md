---
title: Supported Boards & SoCs
description: Complete list of supported boards, SoCs, CPU architectures, and eFEX defconfigs in SyterKit
---

SyterKit organizes configurations into two categories:
1. **Board-level configurations (`boards/<board>/configs/`)**: Provide `sram` (on-chip SRAM bootloaders and bare-metal apps) and `dram` (larger test and utility apps running in external DRAM) build modes.
2. **SoC-level eFEX configurations (`soc/<soc>/configs/`)**: Provide board-agnostic returnable eFEX firmware configured at runtime via host-injected parameters.

## Supported Boards

| Board | SoC | CPU Cores | Primary Defconfigs |
| --- | --- | --- | --- |
| **TinyVision** | V851se / V851s3 (`sun8iw21`) | 1 × Cortex-A7 | `tinyvision_sram_defconfig`, `tinyvision_dram_defconfig` |
| **LonganPi 3H** | H618 (`sun50iw9`) | 4 × Cortex-A53 | `longanpi-3h_sram_defconfig`, `longanpi-3h_dram_defconfig` |
| **Avaota A1** | T527 / A527 (`sun55iw3`) | 8 × Cortex-A55 | `avaota-a1_sram_defconfig`, `avaota-a1_dram_defconfig` |
| **Avaota M1** | A537 (`sun65iw1`) | 6 × Cortex-A53 + 2 × Cortex-A73 | `avaota-m1_sram_defconfig`, `avaota-m1_dram_defconfig` |
| **Radxa Cubie A7A** | A733 (`sun60iw2`) | 6 × Cortex-A55 + 2 × Cortex-A76 | `radxa-cubie-a7a_sram_defconfig`, `radxa-cubie-a7a_dram_defconfig` |
| **Radxa Cubie A7Z** | A733 (`sun60iw2`) | 6 × Cortex-A55 + 2 × Cortex-A76 | `radxa-cubie-a7z_sram_defconfig`, `radxa-cubie-a7z_dram_defconfig` |
| **Avaota F1** | V821 (`sun300iw1`) | XuanTie E907 + Andes A27L2 | `avaota-f1_sram_defconfig`, `avaota-f1_dram_defconfig` |
| **Avaota F2** | V861 (`sun252iw1`) | XuanTie E907 + 2 × XuanTie C907 | `avaota-f2_sram_defconfig`, `avaota-f2_c907_rv32i_sram_defconfig`, `avaota-f2_c907_rv64i_sram_defconfig`, `avaota-f2_c907_rv32i_smp_defconfig` |
| **YuzukiNeko** | F101 (`sun252iw2`) | XuanTie C907 | `yuzukineko_rv32_sram_defconfig`, `yuzukineko_rv32_usb_sram_defconfig`, `yuzukineko_rv32_rust_sram_defconfig`, `yuzukineko_rv64_sram_defconfig` |
| **Yuzuki CardSight** | V861 (`sun252iw1`) | XuanTie E907 / C907 | `yuzuki-cardsight_sram_defconfig`, `yuzuki-cardsight_c907_rv32i_sram_defconfig`, `yuzuki-cardsight_efex_defconfig` |
| **TLT153 MiniEVM** | T153 (`sun8iw22`) | 4 × Cortex-A7 | `tlt153-minievm_sram_defconfig`, `tlt153-minievm_dram_defconfig` |
| **TLT536 EVM** | T536 (`sun55iw6`) | 4 × Cortex-A55 | `tlt536-evm_sram_defconfig` |

## Supported SoC-Level eFEX Targets

| SoC Codename | Common Chips | eFEX Defconfig |
| --- | --- | --- |
| `sun8iw21` | V851s / V851se / V853 | `sun8iw21_efex_defconfig` |
| `sun8iw22` | T153 | `sun8iw22_efex_defconfig` |
| `sun252iw1` | V861 | `sun252iw1_efex_defconfig` |
| `sun252iw2` | F101 | `sun252iw2_rv32_efex_defconfig` |
| `sun300iw1` | V821 | `sun300iw1_efex_defconfig` |
| `sun50iw9` | H616 / H618 | `sun50iw9_efex_defconfig` |
| `sun55iw3` | T527 / A527 | `sun55iw3_efex_defconfig` |
| `sun55iw6` | T536 | `sun55iw6_efex_defconfig` |
| `sun60iw2` | A733 | `sun60iw2_lpddr4_efex_defconfig`, `sun60iw2_lpddr5_efex_defconfig` |
| `sun65iw1` | A537 | `sun65iw1_efex_defconfig` |
