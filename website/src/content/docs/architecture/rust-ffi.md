---
title: Bare-Metal Rust FFI
description: Integrating no_std Rust static libraries with C FFI in SyterKit bare-metal firmware
---

SyterKit supports optional bare-metal `no_std` Rust integration (for example, `yuzukineko_rv32_rust_sram_defconfig`). You can write application logic or safety-critical modules in Rust while reusing SyterKit's existing C peripheral drivers and logging subsystem.

## Mixed C and Rust Build Flow

```mermaid
flowchart LR
    KCFG["Enable CONFIG_RUST in Kconfig"] --> MAKE["scripts/Makefile.rust"]
    MAKE --> CARGO["cargo build --target riscv32imac-unknown-none-elf<br/>(no_std staticlib)"]
    CARGO --> LIBA["lib*.a (Rust Static Library)"]
    C_OBJS["C Object Files (core/drivers/arch)"] --> LD["GNU ld Link"]
    LIBA --> LD
    LD --> BIN["Final Firmware Images (*_fel.bin / *_card.bin)"]
```

## Cross-Language Logging & ABI Adapter

Because Rust cannot safely call C variadic functions (`printf` / `printk(level, fmt, ...)`) directly, `include/log.h` provides a non-variadic FFI entry point:

```c
/**
 * @brief Non-variadic log output for Rust or other FFI callers that format
 *        messages before crossing the C ABI boundary.
 */
void printk_string(int level, const char *message);
```

On the Rust side, format messages into a stack buffer with `core::fmt::Write`, append a `\0` terminator, and call `printk_string` or driver C APIs via `extern "C"`.

## Build Example

```sh
# Install the bare-metal Rust target
rustup target add riscv32imac-unknown-none-elf

# Configure and build a Rust-enabled board target
make O=out yuzukineko_rv32_rust_sram_defconfig
make O=out CROSS_COMPILE=/opt/xuantie/bin/riscv64-unknown-elf- -j$(nproc)
```
