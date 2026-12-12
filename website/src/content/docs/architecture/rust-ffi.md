---
title: 裸机 Rust FFI
description: 在 SyterKit 裸机固件中集成 no_std Rust 静态库与 C FFI 互操作指南
---

SyterKit 支持可选的裸机 `no_std` Rust 集成（例如 `yuzukineko_rv32_rust_sram_defconfig`），允许开发者使用 Rust 编写业务逻辑或安全关键模块，同时直接复用 SyterKit 成熟的 C 语言外设驱动与日志系统。

## C 与 Rust 混合构建流程

```mermaid
flowchart LR
    KCFG["Kconfig 开启 CONFIG_RUST"] --> MAKE["scripts/Makefile.rust"]
    MAKE --> CARGO["cargo build --target riscv32imac-unknown-none-elf<br/>(no_std staticlib)"]
    CARGO --> LIBA["lib*.a (Rust 静态库)"]
    C_OBJS["C 目标文件 (core/drivers/arch)"] --> LD["GNU ld 链接"]
    LIBA --> LD
    LD --> BIN["最终固件镜像 (*_fel.bin / *_card.bin)"]
```

## 跨语言日志与 ABI 适配器

由于 Rust 无法直接安全地调用 C 可变参数函数（`printf` / `printk(level, fmt, ...)`），SyterKit 在 `include/log.h` 中专门提供了非变参 FFI 适配器：

```c
/**
 * @brief 非变参日志输出接口，供 Rust 等外部语言在跨越 C ABI 前完成格式化后调用
 */
void printk_string(int level, const char *message);
```

在 Rust 侧，通过 `core::fmt::Write` 将格式化后的字符串写入栈上缓冲区并附加 `\0` 终止符，随后通过 `extern "C"` 安全调用 `printk_string` 以及各外设驱动的 C 接口。

## 构建示例

```sh
# 安装对应裸机目标
rustup target add riscv32imac-unknown-none-elf

# 配置并编译带 Rust 支持的板卡
make O=out yuzukineko_rv32_rust_sram_defconfig
make O=out CROSS_COMPILE=/opt/xuantie/bin/riscv64-unknown-elf- -j$(nproc)
```
