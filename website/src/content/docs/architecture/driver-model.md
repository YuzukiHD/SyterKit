---
title: 驱动模型 (Driver Model)
description: 理解 SyterKit 无运行时注册表的三层静态驱动架构、显式初始化与 SoC ops 表设计
---

SyterKit 刻意摒弃了重型的运行时驱动/设备总线注册表（`drivers/core.c` 已被移除）。相反，它采用**三层静态组合模型**，让调用图完全可见、可被编译器常量折叠并经由链接器 `--gc-sections` 精准裁剪。

## 三层驱动架构图

```mermaid
flowchart TB
    subgraph Layer3["第 3 层: 应用组合层 (boards/&lt;board&gt;/&lt;app&gt;/main.c)"]
        M["静态分配设备结构体<br/>决定初始化先后顺序与错误处理策略"]
    end

    subgraph Layer2["第 2 层: 外设驱动层 (drivers/&lt;subsys&gt;/)"]
        Common["通用协议与控制逻辑<br/>(如 remoteproc.c / dram.c / serial.c)"]
        Ops["SoC 专有 ops 操作表<br/>(由 Kconfig 静态链接唯一实现)"]
    end

    subgraph Layer1["第 1 层: 编译期 DT 读取层 (dts/include/dt-compatible/)"]
        Reader["always_inline 内联读取器<br/>读取引脚、频率、偏移等板级数据"]
    end

    M -->|"1. 填充配置结构体"| Reader
    Reader -->|"2. 静态常量折叠"| M
    M -->|"3. 显式调用驱动 API"| Common
    Common -->|"4. 分派芯片寄存器操作"| Ops
```

## 通用返回状态码 (`include/driver.h`)

所有驱动遵循统一的返回码约定：

| 宏定义 | 数值 | 含义 |
| --- | --- | --- |
| `DRIVER_OK` | `0` | 操作成功 |
| `DRIVER_ERROR_INVALID` | `-1` | 参数无效、DT 节点缺失或硬件初始化失败 |
| `DRIVER_ERROR_EXISTS` | `-2` | 目标资源或实例已存在 |

## 显式初始化范式

每个应用在 `main()` 中自行声明静态设备实例并显式调用初始化函数：

```c
#include <driver.h>
#include <dt-compatible/serial-dt.h>
#include <dt-compatible/i2c-dt.h>
#include <dt-compatible/dram-dt.h>
#include <drivers/clk/clk.h>
#include <drivers/pmu/axp.h>

int main(void)
{
    static sunxi_serial_t uart;
    static sunxi_i2c_t i2c;
    static axp_pmu_t pmu;
    static sunxi_dram_t dram;

    if (sunxi_serial_dt_read_stdout(&uart) != DRIVER_OK)
        return DRIVER_ERROR_INVALID;
    sunxi_serial_init(&uart);

    if (sunxi_i2c_dt_read_alias(&i2c, "i2c0") != DRIVER_OK ||
        pmu_axp2202_config(&pmu, &i2c) != DRIVER_OK)
        return DRIVER_ERROR_INVALID;

    sunxi_clk_init();
    sunxi_i2c_init(&i2c);
    if (pmu_axp2202_init(&pmu) != DRIVER_OK)
        return DRIVER_ERROR_INVALID;

    if (sunxi_dram_dt_read_alias(&dram, "dram0") != DRIVER_OK ||
        sunxi_dram_init(&dram) == 0U)
        return DRIVER_ERROR_INVALID;

    return DRIVER_OK;
}
```

## SoC 操作表 (`ops`) 与 PMU 例外设计

1. **SoC 操作表**：对于不同芯片硬件差异较大的子系统（如 `remoteproc`、`dram`、`psram`、`sid`），驱动通用层仅依赖一个编译期唯一链接的 `extern const ..._ops_t` 表，不进行运行时 `compatible` 扫描。
2. **PMU 显式芯片选择**：不同 AXP 电源芯片的 I2C 寄存器布局与上电序列差异极大，因此 PMU 不通过 DTS `compatible` 自动匹配，而是由应用直接调用真实芯片 API（如 `pmu_axp2202_config(&pmu, &i2c)`、`pmu_axp1530_config(&pmu, &i2c)`），仅将 DTS 读取出的 I2C 控制器传入。

## 每驱动独立日志级别

SyterKit 通过 `drivers/log-level.mk` 为全部 22 个驱动子系统提供独立的 Kconfig 日志阈值（`DRIVER_<SUBSYS>_LOG_GLOBAL` / `MUTE` / `ERROR` / `WARNING` / `INFO` / `DEBUG` / `TRACE`），可在不淹没全局串口输出的前提下单独开启某个驱动的调试日志。
