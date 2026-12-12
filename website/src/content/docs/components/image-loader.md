---
title: 内核镜像加载器 (Image Loader)
description: 解析 Linux zImage、U-Boot uImage 与 Android bImage 镜像头并定位内核入口地址
---

`core/image/` 提供轻量级内核镜像头校验与入口解析接口，供 `syter_boot` 等引导应用在从 SD/eMMC、SPI Flash 或 UFS 读取内核镜像至 DRAM 后获取真实跳转地址。

## 镜像解析流程

```mermaid
flowchart TD
    LOAD["从存储介质读取内核文件至 DRAM addr"] --> TYPE{"识别镜像格式"}
    TYPE -- "Linux zImage" --> ZIMG["zImage_loader(addr, &entry)<br/>校验偏移 0x24 魔数 0x016f2818"]
    TYPE -- "Legacy U-Boot uImage" --> UIMG["uImage_loader(addr, &entry)<br/>跳过 64 字节 uImage 头部"]
    TYPE -- "Android bImage" --> BIMG["bImage_loader(addr, &entry)<br/>(预留接口，当前返回 -1)"]
    ZIMG -- "返回 0" --> JUMP["关闭 Cache/MMU 并携带 DTB 跳转至 entry"]
    UIMG -- "返回 1" --> JUMP
```

## 核心结构体与 API (`include/image/image_loader.h`)

```c
#define LINUX_ZIMAGE_MAGIC 0x016f2818

typedef struct {
    uint32_t code[9];
    uint32_t magic;
    uint32_t start;
    uint32_t end;
} linux_zimage_header_t;
```

| 函数签名 | 返回值 | 说明 |
| --- | --- | --- |
| `int zImage_loader(uint8_t *addr, uint32_t *entry)` | `0` 成功 / `-1` 魔数无效 | 验证 ARM Linux `zImage` 头部魔数并解析入口地址 |
| `int uImage_loader(uint8_t *addr, uint32_t *entry)` | `1` | 跳过 64 字节 U-Boot 传统头，返回载荷起始地址 |
| `int bImage_loader(uint8_t *addr, uint32_t *entry)` | `-1` | Android boot image 解析占位接口（尚未实现） |
