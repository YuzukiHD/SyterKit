---
title: CoreMark Benchmark
description: Bare-metal EEMBC CoreMark port architecture, RISC-V SMP multi-core support, Kconfig options, and API reference in SyterKit
---

`components/coremark/` integrates the unmodified upstream **EEMBC CoreMark** core sources (linked-list processing, matrix manipulation, state machine, and CRC calculation) alongside a SyterKit bare-metal port layer in `components/coremark/syterkit/` supporting both single-core and dual-core RISC-V SMP runs.

## Port Architecture

```mermaid
flowchart TB
    APP["Application main()<br/>Calls coremark_main()"] --> CORE["CoreMark Core<br/>(core_main / list / matrix / state / util)"]
    CORE --> PORT["SyterKit Port Layer (syterkit/core_portme.c)"]
    PORT --> TIMER["Microsecond Timer<br/>time_us() (EE_TICKS_PER_SEC = 1000000)"]
    PORT --> POOL["Static 64B-Aligned Memory Pool<br/>pool[MULTITHREAD][2048] avoids false sharing"]
    PORT --> UART["Serial Output<br/>ee_printf() -> uart_send_char() -> uart_putchar()"]
    PORT -. "MULTITHREAD > 1" .-> SMP["RISC-V SMP Multi-Core Dispatch<br/>&lt;smp.h&gt; runs multiple harts in parallel"]
```

## Execution Sequence

```mermaid
sequenceDiagram
    participant App as Application
    participant CM as coremark_main()
    participant Port as core_portme.c
    participant HW as Timer / UART / SMP

    App->>CM: Initialize console and clocks, then call coremark_main()
    CM->>Port: portable_init() initializes port context
    CM->>Port: portable_malloc() allocates workspace from 64B-aligned static SRAM pool
    CM->>Port: start_time() records time_us()
    CM->>HW: Run List/Matrix/State/CRC iterations (single-core or SMP multi-core)
    CM->>Port: stop_time() reads time_us() and computes Iterations/Sec
    CM->>HW: Print score and CRC verification via ee_printf()
    CM->>Port: portable_fini() & portable_free() reset memory pool
```

## Kconfig Options

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `CONFIG_COMPONENT_COREMARK` | `bool` | `n` | Enables the CoreMark component and SyterKit port layer |
| `CONFIG_COREMARK_THREADS` | `int (1..2)` | `1` | Number of harts running in parallel; setting `2` depends on `CONFIG_ARCH_SMP` and reports the combined dual-core score |
| `CONFIG_COREMARK_ITERATIONS` | `int` | `0` | Iteration count; `0` auto-detects a count so runtime falls within 10–100 seconds |
| `CONFIG_COREMARK_CPU_MV` | `int` | `0` | CPU core voltage in mV set before running (e.g., AXP333 DCDC1); `0` leaves voltage unchanged |
| `CONFIG_COREMARK_CPU_MHZ` | `int` | `0` | CPU frequency in MHz (multiple of 24) set before running; `0` keeps the default frequency from `sunxi_clk_init()` |

## Core API Reference

| Function Signature | Source File | Description |
| --- | --- | --- |
| `int coremark_main(void)` | `core_main.c` | Main entry point for CoreMark (`MAIN_HAS_NOARGC=1`) |
| `void portable_init(core_portable *p, int *argc, char *argv[])` | `core_portme.c` | Initializes the platform port context |
| `void portable_fini(core_portable *p)` | `core_portme.c` | Cleans up the platform port context |
| `void start_time(void)` / `void stop_time(void)` | `core_portme.c` | Captures start and stop microsecond timestamps using `time_us()` |
| `CORE_TICKS get_time(void)` / `secs_ret time_in_secs(CORE_TICKS ticks)` | `core_portme.c` | Computes elapsed ticks and converts them to seconds |
| `void *portable_malloc(ee_size_t size)` / `void portable_free(void *p)` | `core_portme.c` | Allocates and frees 2048-byte blocks from a 64-byte cache-line-aligned static SRAM pool |
| `int ee_printf(const char *fmt, ...)` | `ee_printf.c` | Lightweight floating-point and integer formatted serial output |

## Usage Example

```c
extern int coremark_main(void);

int main(void)
{
    sunxi_serial_init_stdout();
    sunxi_clk_init();
    coremark_main();
    return 0;
}
```
