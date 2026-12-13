---
title: Compile-Time Device Tree (dt2c)
description: How SyterKit uses dt2c to compile Linux-style board.dts files into static C data
---

SyterKit describes board-level hardware resources in standard Linux-style device tree sources (`boards/<board>/board.dts`) and converts them at **compile time** into an immutable C header (`generated/fdt_generated.h`) using the host tool `dt2c`.

## Separation Between the Two Device Trees

| Device Tree | Consumer | Access Interface | Lifecycle |
| --- | --- | --- | --- |
| `boards/<board>/board.dts` | SyterKit's own drivers | `dt2c` + `<dt2c/dt.h>` + `dts/include/dt-compatible/*.h` | Compiled into firmware, constant-folded, and stripped of unused entries by the linker |
| Linux kernel `.dtb` payload | Next-stage Linux kernel and `fdt_wrapper` | `libfdt` (`lib/fdt/`) | External binary DTB residing in DRAM at runtime |

## dt2c Compilation Pipeline

```mermaid
flowchart TD
    DTS["boards/&lt;board&gt;/board.dts"] --> DT2C["dt2c Compiler"]
    INC["dts/include/ Shared Headers"] --> DT2C
    BIND["dts/bindings/*.yaml Validation Schemas"] --> DT2C
    COMPAT["DT2C_DRIVER_COMPAT() List of Selected Drivers"] --> DT2C

    DT2C --> HDR["include/generated/fdt_generated.h<br/>Immutable C Tree Structures"]
    DT2C --> JSON["devicetree.json<br/>Normalized Nodes & Binding Report"]
    DT2C --> DEP["devicetree.d<br/>Incremental Make Dependencies"]

    HDR --> READERS["dts/include/dt-compatible/*-dt.h<br/>static inline __attribute__((always_inline))"]
    READERS --> CFG["Static Driver Config Structs<br/>(GCC Constant Folding + --gc-sections)"]
```

## Driver Compatibility Ownership

Each device-tree-aware driver declares the `compatible` string it owns in its source file using `DT2C_DRIVER_COMPAT` (defined in `include/dt2c/driver.h`; expands to nothing during target compilation and emits zero object bytes):

```c
#include <dt2c/driver.h>

DT2C_DRIVER_COMPAT("allwinner,sunxi-i2c");
```

When a YAML schema under `dts/bindings/` sets `dt2c,device: true` and `board.dts` enables a matching node without the corresponding driver selected in Kconfig, `dt2c` fails before compilation begins, catching missing driver configs early instead of failing silently at runtime.

## Example DTS Node (UART + Pinctrl)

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

## Adding a New Device Tree Binding

1. Add a YAML schema under `dts/bindings/<category>/`.
2. Add `DT2C_DRIVER_COMPAT("vendor,device")` at the end of the driver's `.c` file.
3. Describe the node, clock gate, reset, and pinctrl phandle in `boards/<board>/board.dts`.
4. Implement `static inline __attribute__((always_inline))` reader helpers in `dts/include/dt-compatible/<name>-dt.h`.
5. Add unit tests covering valid and missing properties under `test/`.
