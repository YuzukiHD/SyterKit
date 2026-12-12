---
title: CLI 交互式 Shell 组件
description: SyterKit 内置轻量级交互式命令行 (msh) 的架构、行编辑、历史记录与自定义命令扩展 API
---

`core/cli/` 实现了专为裸机调试设计的交互式 Shell（`msh`），支持 ANSI 终端转义序列行编辑、命令历史回溯、参数词法解析以及静态注册的应用扩展命令表。

## 命令执行流程

```mermaid
flowchart LR
    UART["串口输入<br/>uart_getchar()"] --> EDIT["lineedit.c<br/>行编辑与光标控制"]
    EDIT --> HIST["history.c<br/>上下键历史记录"]
    HIST --> PARSE["parse.c<br/>msh_parse_line() 分词解析"]
    PARSE --> DISP["commands.c<br/>msh_do_command()"]
    DISP --> BUILTIN["内置命令表<br/>help/echo/history/hexdump/read32/write32/ls/screenfetch"]
    DISP --> USER["用户命令表<br/>msh_user_commands"]
```

## 内置命令一览 (`core/cli/cmd/`)

| 命令 | 说明 |
| --- | --- |
| `help` | 列出所有内置及用户注册命令，或查看指定命令用法 |
| `echo` | 回显参数文本 |
| `history` | 显示历史命令列表 |
| `hexdump` | 以十六进制 + ASCII 格式转储指定物理内存区域 |
| `read32` | 读取 32 位 MMIO 寄存器或内存地址值 |
| `write32` | 向指定 32 位地址写入值（硬件寄存器现场调试利器） |
| `ls` | 列出 FatFS 挂载存储介质中的文件目录 |
| `screenfetch` | 打印 SyterKit ASCII Logo、芯片与系统信息 |

## 核心数据结构与 API (`include/cli/cli.h`, `cli_shell.h`)

```c
typedef struct msh_command_entry {
    const char *name;
    int (*func)(int argc, const char **argv);
    const char *description;
    const char *usage;
} msh_command_entry;
```

| API / 宏 | 功能说明 |
| --- | --- |
| `int syterkit_shell_attach(const msh_command_entry *cmdlist)` | 启动交互式 Shell 主循环（通常不返回）；`cmdlist` 为 `NULL` 时仅启用内置命令 |
| `void msh_set_prompt(char *str)` | 设置命令行提示符（调用方需保证字符串生命周期有效） |
| `int msh_get_cmdline(char *cmdline)` | 读取一行经编辑的命令（缓冲区至少 `MSH_CMDLINE_CHAR_MAX` 字节） |
| `const char *msh_parse_line(const char *cmdline, char *argvbuf, int *pargc, char **pargv)` | 解析单条命令为 `argc`/`argv` |
| `int msh_do_command(const msh_command_entry *cmdp, int argc, const char **argv)` | 在命令表中查找并执行命令 |
| `msh_declare_command(name)` / `msh_define_help(name, desc, usage)` / `msh_define_command(name)` | 声明与定义自定义命令的辅助宏 |

## 注册自定义命令示例

```c
#include <cli/cli_shell.h>

static int cmd_hello(int argc, const char **argv)
{
    uart_printf("Hello from SyterKit CLI! argc=%d
", argc);
    return 0;
}

static const msh_command_entry my_cmds[] = {
    { "hello", cmd_hello, "Print greeting", "hello [args...]" },
    msh_command_end,
};

int main(void)
{
    msh_set_prompt("SyterKit> ");
    syterkit_shell_attach(my_cmds);
    return 0;
}
```
