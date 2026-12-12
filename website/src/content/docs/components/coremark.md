---
title: CoreMark 性能基准组件
description: EEMBC CoreMark 在 SyterKit 裸机环境中的移植架构、多核 SMP 支持、Kconfig 配置与完整 API
---

`components/coremark/` 集成了未经修改的上游 **EEMBC CoreMark** 核心源码（链表操作、矩阵运算、状态机与 CRC 校验），并在 `components/coremark/syterkit/` 实现了专为 SyterKit 裸机环境优化的移植层（支持单核与双核 RISC-V SMP 并行打分）。

## 移植架构图

```mermaid
flowchart TB
    APP["应用 main()<br/>调用 coremark_main()"] --> CORE["CoreMark 核心<br/>(core_main / list / matrix / state / util)"]
    CORE --> PORT["SyterKit 移植层 (syterkit/core_portme.c)"]
    PORT --> TIMER["微秒计时器<br/>time_us() (EE_TICKS_PER_SEC = 1000000)"]
    PORT --> POOL["静态 64B 对齐内存池<br/>pool[MULTITHREAD][2048] 避免伪共享"]
    PORT --> UART["串口输出<br/>ee_printf() -> uart_send_char() -> uart_putchar()"]
    PORT -. "MULTITHREAD > 1" .-> SMP["RISC-V SMP 多核调度<br/>&lt;smp.h&gt; 并行运行多 Hart"]
```

## 执行流程

```mermaid
sequenceDiagram
    participant App as 应用程序
    participant CM as coremark_main()
    participant Port as core_portme.c
    participant HW as Timer / UART / SMP

    App->>CM: 初始化控制台与时钟后调用 coremark_main()
    CM->>Port: portable_init() 初始化上下文
    CM->>Port: portable_malloc() 从 64B 对齐静态 SRAM 池分配工作区
    CM->>Port: start_time() 记录 time_us()
    CM->>HW: 单核或 SMP 多核并行执行 List/Matrix/State/CRC 迭代
    CM->>Port: stop_time() 读取 time_us() 并计算 Iterations/Sec
    CM->>HW: 通过 ee_printf() 输出完整成绩与 CRC 校验结果
    CM->>Port: portable_fini() & portable_free() 重置内存池
```

## Kconfig 配置选项

| 配置项 | 类型 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `CONFIG_COMPONENT_COREMARK` | `bool` | `n` | 启用 CoreMark 组件与 SyterKit 移植层 |
| `CONFIG_COREMARK_THREADS` | `int (1..2)` | `1` | 并行运行的 Hart 数量；设为 `2` 时依赖 `CONFIG_ARCH_SMP`，最终分数为双核之和 |
| `CONFIG_COREMARK_ITERATIONS` | `int` | `0` | 迭代次数；`0` 表示自动探测使运行时间落在 10~100 秒内 |
| `CONFIG_COREMARK_CPU_MV` | `int` | `0` | 运行前设置的 CPU 核心电压（mV，如 AXP333 DCDC1）；`0` 保持不变 |
| `CONFIG_COREMARK_CPU_MHZ` | `int` | `0` | 运行前设置的 CPU 频率（MHz，24 的倍数）；`0` 保持 `sunxi_clk_init()` 默认频率 |

## 核心 API 参考

| 函数签名 | 所在文件 | 功能说明 |
| --- | --- | --- |
| `int coremark_main(void)` | `core_main.c` | CoreMark 基准测试主入口（`MAIN_HAS_NOARGC=1`） |
| `void portable_init(core_portable *p, int *argc, char *argv[])` | `core_portme.c` | 初始化平台移植上下文 |
| `void portable_fini(core_portable *p)` | `core_portme.c` | 清理移植上下文 |
| `void start_time(void)` / `void stop_time(void)` | `core_portme.c` | 基于 `time_us()` 记录起止微秒时间戳 |
| `CORE_TICKS get_time(void)` / `secs_ret time_in_secs(CORE_TICKS ticks)` | `core_portme.c` | 计算耗时 ticks 与秒数 |
| `void *portable_malloc(ee_size_t size)` / `void portable_free(void *p)` | `core_portme.c` | 从 64 字节 Cache Line 对齐的静态 SRAM 池分配/释放 2048B 块 |
| `int ee_printf(const char *fmt, ...)` | `ee_printf.c` | 轻量级浮点/整数格式化输出至串口 |

## 使用示例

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
