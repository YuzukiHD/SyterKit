---
title: Setup & Build
description: Install cross-compilation toolchains, configure a defconfig, and build SyterKit firmware images
---

SyterKit uses a **GNU Make + Kconfig + dt2c** build system with out-of-tree build support (`O=`). Standard C firmware builds do not require CMake or a Rust toolchain.

## 1. Host Dependencies

On Ubuntu / Debian Linux, install the host build tools and the ARM32 bare-metal cross-compiler:

```sh
sudo apt-get update
sudo apt-get install -y build-essential gcc-arm-none-eabi flex bison libncurses-dev pkg-config ripgrep
```

> **Note**: The repository ships a statically linked Linux x86_64 `tools/bin/dt2c` binary and its headers, so standard builds do not need the `tools/dt2c` submodule or Rust. On non-x86_64 hosts, run `git submodule update --init tools/dt2c` to build it automatically with Cargo, or pass an external installation via `DT2C=/path/to/dt2c DT2C_INCLUDE=/path/to/include`.

### RISC-V Toolchain

For RISC-V targets (such as V821, V861, F101, Avaota F1/F2, and YuzukiNeko), install the XuanTie 900 toolchain matching the ISA/ABI selected in Kconfig (for example, `Xuantie-900-gcc-elf-newlib-x86_64-V3.2.0`) and pass its prefix via `CROSS_COMPILE`:

```sh
make O=out avaota-f1_sram_defconfig
make O=out CROSS_COMPILE=/opt/xuantie/bin/riscv64-unknown-elf- -j$(nproc)
```

## 2. Build Pipeline

```mermaid
flowchart LR
    A["make list-defconfigs<br/>List board/SoC configs"] --> B["make O=out &lt;board&gt;_defconfig<br/>Generate .config"]
    B --> C["make O=out menuconfig<br/>(Optional) Customize options"]
    C --> D["make O=out -j$(nproc)<br/>Run full build"]
    D --> E["dt2c parses board.dts<br/>Generates fdt_generated.h"]
    E --> F["Cross-compile core/lib/drivers/app<br/>Link FEL and BIN ELFs"]
    F --> G["mksunxi checksum &amp; padding<br/>Output fel.bin / card.bin / spi.bin"]
```

## 3. Configuration & Build Example

Using **TinyVision (V851se/V851s3, ARM Cortex-A7)**:

```sh
# 1. List all board-level and SoC-level defconfigs
make list-defconfigs

# 2. Select a board configuration (O=out keeps the source tree clean)
make O=out tinyvision_sram_defconfig

# 3. Build all enabled applications in parallel
make O=out -j$(nproc)
```

To build a single application (such as `syter_boot`):

```sh
make O=out list-apps
make O=out syter_boot -j$(nproc)
```

## 4. Common Make Targets

| Target | Description |
| --- | --- |
| `make list-defconfigs` | List all available defconfigs under `boards/` and `soc/` |
| `make menuconfig` | Launch the ncurses configuration UI to edit `.config` |
| `make savedefconfig` | Generate a minimal `defconfig` suitable for committing |
| `make list-apps` | List all applications enabled in the current configuration |
| `make <app>` | Build only the specified application and its bootable images |
| `make firmware` | Build board companion firmware (such as coprocessor images) |
| `make utilities` | Build standalone BL33 utilities |
| `make artifacts` | Build application images, companion firmware, and utilities together |
| `make check` | Validate Makefile/Kconfig structure, Doxygen comments, and all defconfigs |
| `make test` | Run host-side unit tests and QEMU integration tests |
| `make docs` | Generate Doxygen HTML API documentation |
| `make clean` / `make distclean` | Remove build outputs / remove all build outputs including `.config` |

## 5. Build Artifacts

After compilation, each application produces 7 files under `out/build/<board>/<app_mode>/<app>/`:

| Filename | Purpose |
| --- | --- |
| `<app>_fel.bin` | Bare-metal image downloaded directly into SRAM over USB FEL (e.g., via `xfel`) |
| `<app>_card.bin` | SD/eMMC boot image padded to 512B boundaries with an eGON.BT0 checksum via `mksunxi` |
| `<app>_spi.bin` | SPI NOR / SPI NAND boot image padded to 8 KiB boundaries with checksum via `mksunxi` |
| `<app>_fel.elf` / `<app>_bin.elf` | ELF executables with debug symbols for GDB and `objdump` |
| `<app>_fel.map` / `<app>_bin.map` | GNU ld memory layout map files |
