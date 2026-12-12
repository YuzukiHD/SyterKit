---
title: eFEX 运行时参数区 (ABI v1)
description: 详解 SyterKit 返回式 eFEX 固件的 4 KiB 参数区结构、键编码规则与主机交互流程
---

全志芯片在 USB FEL 烧录阶段常需加载一段临时初始化固件（如 `sun55iw3_efex_defconfig`）完成 PMU 供电与 DRAM 校准，然后返回 BROM。为了让同一份 SoC 级 eFEX 镜像适配不同板卡（不同串口引脚、不同电压轨、不同 DDR 参数），SyterKit 定义了 **eFEX 运行时参数区（ABI v1，`include/efex.h`）**。

## 交互流程

```mermaid
sequenceDiagram
    participant Host as 主机工具 (xfel / 烧录器)
    participant Img as eFEX 镜像 (含 4KiB 参数区)
    participant Target as 目标芯片 (SyterKit eFEX)

    Host->>Img: 读取偏移 +0x30 的 efex_param_desc ("SKEP") 获取参数区地址与大小
    Host->>Img: 写入 efex_param_hdr ("SKPA") 与 {key, value} 键值表
    Host->>Target: 通过 FEL 下载镜像（或覆盖参数区）并执行 exec
    Target->>Target: efex_param_load() 校验魔数与累加和，逐项应用配置并置位 APPLIED
    Target->>Target: 初始化 UART / PMU / DRAM / PSRAM
    Target->>Target: 写入结果条目 (OUTPUT 标志) 与 status="DONE"，恢复上下文返回 BROM
    Host->>Target: 通过 FEL 读回参数区，检查 status 与 DRAM 容量等输出字段
```

## 内存布局与核心结构

- **描述符位置**：位于 eGON 启动头偏移 `+0x30` 处（16 字节 `struct efex_param_desc`，魔数 `"SKEP"`），指向 4096 字节对齐的 `struct efex_param_area`。
- **头部结构（32 字节 `struct efex_param_hdr`）**：包含魔数 `0x41504b53`（`"SKPA"`）、版本号 `1`、条目数 `count`、容量 `capacity`（最大 508 项）、32 位校验和 `checksum`、目标状态 `status`（`DONE`/`FAIL`/`BADP`）及 `main()` 返回值 `ret`。
- **键编码（32-bit `key`）**：
  - `bit[31]`：`EFEX_PARAM_APPLIED`（目标已应用该输入项）
  - `bit[30]`：`EFEX_PARAM_OUTPUT`（目标写回的输出项）
  - `bit[29:24]`：分组号 `group`
  - `bit[23:8]`：字段 ID 或 PMU 编号
  - `bit[7:0]`：数组索引或电源轨编号

## 参数分组表

| 分组宏 | 编号 | 覆盖配置项 |
| --- | --- | --- |
| `EFEX_PARAM_GROUP_UART` | `0x01` | 基址、波特率、TX/RX 引脚与复用、时钟门控/复位、数据位/停止位/校验位 |
| `EFEX_PARAM_GROUP_PMU_TWI` | `0x02` | PMU 所挂 I2C/TWI 控制器基址、速率、SCL/SDA 引脚与门控 |
| `EFEX_PARAM_GROUP_PMU_RAIL` | `0x03` | 指定 PMU 编号与电源轨编号的目标电压（mV） |
| `EFEX_PARAM_GROUP_DRAM` | `0x04` | 32 字 DRAM 参数数组、基址、大小及输出字段 `MEM_SIZE_MB` |
| `EFEX_PARAM_GROUP_PSRAM` | `0x05` | PSRAM 参数数组、基址、大小与输出容量 |
| `EFEX_PARAM_GROUP_APP` | `0x3f` | 24 位应用自定义扩展键 `EFEX_PARAM_APP(n)` |
