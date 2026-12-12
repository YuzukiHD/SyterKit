---
title: 编译期设备树 (dt2c)
description: 深入解析 SyterKit 如何使用 dt2c 将 Linux 风格 board.dts 转换为零开销的编译期 C 数据
---

SyterKit 使用标准 Linux 风格的设备树源文件（`boards/<board>/board.dts`）描述固件所需的板级硬件资源，并在**编译期**通过主机工具 `dt2c` 将其转换为不可变 C 头文件 `generated/fdt_generated.h`。

## 两套设备树的分工边界

| 设备树类型 | 消费者 | 访问接口 | 生命周期 |
| --- | --- | --- | --- |
| `boards/<board>/board.dts` | SyterKit 自身驱动 | `dt2c` + `<dt2c/dt.h>` + `dts/include/dt-compatible/*.h` | 编译进固件并在编译期常量折叠，未使用数据被链接器回收 |
| Linux 内核 `.dtb` 载荷 | 下一阶段 Linux 内核与 `fdt_wrapper` | `libfdt` (`lib/fdt/`) | 运行时存在于 DRAM 中的外部二进制 DTB |

## dt2c 编译流水线

```mermaid
flowchart TD
    DTS["boards/&lt;board&gt;/board.dts"] --> DT2C["dt2c 编译器"]
    INC["dts/include/ 公共头文件"] --> DT2C
    BIND["dts/bindings/*.yaml 校验 Schema"] --> DT2C
    COMPAT["选中驱动的 DT2C_DRIVER_COMPAT() 清单"] --> DT2C

    DT2C --> HDR["include/generated/fdt_generated.h<br/>不可变 C 树结构"]
    DT2C --> JSON["devicetree.json<br/>规范化节点与绑定匹配报告"]
    DT2C --> DEP["devicetree.d<br/>Make 增量编译依赖"]

    HDR --> READERS["dts/include/dt-compatible/*-dt.h<br/>static inline __attribute__((always_inline))"]
    READERS --> CFG["驱动静态配置结构体<br/>(GCC 常量折叠 + --gc-sections)"]
```

## 驱动兼容性所有权声明

每个支持设备树的驱动在源文件中通过宏声明其拥有的 `compatible` 字符串（定义于 `include/dt2c/driver.h`，在目标代码编译时展开为空，不产生任何目标字节）：

```c
#include <dt2c/driver.h>

DT2C_DRIVER_COMPAT("allwinner,sunxi-i2c");
```

如果 `dts/bindings/` 中某个 YAML Schema 声明了 `dt2c,device: true`，而板级 `board.dts` 启用了该节点但 Kconfig 未选中对应驱动，`dt2c` 会在编译前直接报错，杜绝“配置漏选驱动导致运行时静默失败”。

## 典型 DTS 节点示例（UART + Pinctrl）

```c
/ {
    aliases {
        serial0 = &uart0;
    };

    chosen {
        stdout-path = &uart0;
    };

    pio: pinctrl@2000000 {
        compatible = "allwinner,sunxi-pinctrl";
        reg = <0x02000000 0x800>;
        status = "okay";

        uart0_pins: uart0-pins {
            allwinner,pins =
                <SUNXI_GPIO_PORT_B 9 2>,
                <SUNXI_GPIO_PORT_B 10 2>;
        };
    };

    uart0: serial@2500000 {
        compatible = "allwinner,sunxi-uart";
        reg = <0x02500000 0x400>;
        current-speed = <115200>;
        clock-frequency = <24000000>;
        allwinner,uart-id = <0>;
        allwinner,clock-gate = <0x0200190c 0>;
        allwinner,reset = <0x0200190c 16>;
        pinctrl-names = "default";
        pinctrl-0 = <&uart0_pins>;
        status = "okay";
    };
};
```

## 新增设备树绑定步骤

1. 在 `dts/bindings/<category>/` 下编写 YAML Schema。
2. 在对应驱动 `.c` 文件末尾添加 `DT2C_DRIVER_COMPAT("vendor,device")`。
3. 在 `boards/<board>/board.dts` 中描述节点、时钟门控、复位与 pinctrl phandle。
4. 在 `dts/include/dt-compatible/<name>-dt.h` 中编写 `static inline __attribute__((always_inline))` 读取函数。
5. 在 `test/` 中补充合法属性与缺省属性的单元测试。
