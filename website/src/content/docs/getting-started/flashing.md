---
title: 镜像烧录与启动
description: 全志 BROM 启动介质布局及 SD/eMMC、SPI Flash、USB FEL 烧录方法
---

全志 SoC 片上 **BROM（Boot ROM）** 在上电后会按固定顺序探测外部启动介质，校验 `eGON.BT0` 头部魔数与 32 位累加和后，将 SyterKit 加载到片上 SRAM 并跳转执行。

## 全志 BROM 启动探测流程

```mermaid
flowchart TD
    POR["芯片上电复位 (POR)"] --> FELPin{"检测 FEL 按键或<br/>RTC FEL 标志?"}
    FELPin -- 是 --> USBFEL["进入 USB FEL 刷机模式"]
    FELPin -- 否 --> SD["探测 SD0 / TF 卡<br/>偏移 8KiB (MBR) 或 128KiB (GPT)"]
    SD -- 校验通过 --> RunSRAM["加载至 SRAM 并执行 SyterKit"]
    SD -- 失败 --> SPI["探测 SPI NOR / SPI NAND<br/>偏移 0 / 64KiB / 128KiB"]
    SPI -- 校验通过 --> RunSRAM
    SPI -- 失败 --> EMMC["探测 eMMC / UFS<br/>偏移 8KiB / 128KiB"]
    EMMC -- 校验通过 --> RunSRAM
    EMMC -- 失败 --> USBFEL
```

## 1. SD / eMMC 启动烧录

> **警告**：`dd` 直接写入块设备会覆盖目标扇区数据，请务必使用 `lsblk` 确认 `/dev/sdX` 设备节点。

### MBR 分区表介质（BROM 偏移 8 KiB）

```sh
sudo dd if=syter_boot_card.bin of=/dev/sdX bs=1024 seek=8 conv=fsync
```

### GPT 分区表介质（BROM 备用偏移 128 KiB）

由于 GPT 分区表头占据前 34 个扇区（17 KiB），全志较新 SoC 的 BROM 支持从 128 KiB 偏移加载：

```sh
sudo dd if=syter_boot_card.bin of=/dev/sdX bs=1024 seek=128 conv=fsync
```

## 2. SPI NOR / SPI NAND 烧录

全志 BROM 在 SPI Flash 上支持多副本冗余启动（间隔 64 KiB），配合开源工具 [xfel](https://github.com/xboot/xfel) 可完成镜像拼接与烧写：

```sh
# 拼接 3 份冗余副本（每份间隔 64KiB = 32 * 2KiB）
dd if=syter_boot_spi.bin of=spi.img bs=2k
dd if=syter_boot_spi.bin of=spi.img bs=2k seek=32
dd if=syter_boot_spi.bin of=spi.img bs=2k seek=64

# 通过 USB FEL 烧录至 SPI NAND 或 SPI NOR
xfel spinand write 0 spi.img
# 或 SPI NOR:
xfel spinor write 0 spi.img
```

## 3. USB FEL 内存直跑（开发调试推荐）

无需擦写任何 Flash 或插拔 TF 卡，直接将 `_fel.bin` 下载到 SRAM 并运行：

```sh
# 检测芯片连接与型号
xfel version

# 将镜像写入 SRAM 链接地址（例如 0x00028000）并跳转执行
xfel write 0x00028000 hello_world_fel.bin
xfel exec 0x00028000
```

对于 **eFEX 返回式镜像**（如 `sun55iw3_efex_defconfig`），运行完成后会自动恢复 BROM 上下文并返回 FEL 模式，主机可继续通过 `xfel` 读取 `efex_param_area` 中的执行状态或向已初始化的 DRAM 写入后续载荷。
