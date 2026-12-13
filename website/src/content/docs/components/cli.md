---
title: CLI Interactive Shell
description: Architecture, line editing, command history, and custom command registration API for SyterKit's lightweight interactive shell (msh)
---

`core/cli/` implements an interactive shell (`msh`) built for bare-metal debugging. It supports ANSI escape-sequence line editing, command history navigation, lexical argument parsing, and statically registered application command tables.

## Command Execution Flow

```mermaid
flowchart LR
    UART["Serial input<br/>uart_getchar()"] --> EDIT["lineedit.c<br/>Line editing & cursor control"]
    EDIT --> HIST["history.c<br/>Up/Down arrow history"]
    HIST --> PARSE["parse.c<br/>msh_parse_line() tokenization"]
    PARSE --> DISP["commands.c<br/>msh_do_command()"]
    DISP --> BUILTIN["Built-in command table<br/>help/echo/history/hexdump/read32/write32/ls/screenfetch"]
    DISP --> USER["User command table<br/>msh_user_commands"]
```

## Built-in Commands (`core/cli/cmd/`)

| Command | Description |
| --- | --- |
| `help` | Lists all built-in and user-registered commands, or displays usage for a specific command |
| `echo` | Echoes argument text to the console |
| `history` | Prints the command history list |
| `hexdump` | Dumps a physical memory region in hexadecimal and ASCII format |
| `read32` | Reads a 32-bit MMIO register or memory address |
| `write32` | Writes a 32-bit value to a target address (useful for live hardware register debugging) |
| `ls` | Lists directory contents on a FatFS-mounted storage medium |
| `screenfetch` | Displays the SyterKit ASCII logo along with chip and system information |

## Core Data Structure & API (`include/cli/cli.h`, `cli_shell.h`)

```c
typedef struct msh_command_entry {
    const char *name;
    int (*func)(int argc, const char **argv);
    const char *description;
    const char *usage;
} msh_command_entry;
```

| API / Macro | Description |
| --- | --- |
| `int syterkit_shell_attach(const msh_command_entry *cmdlist)` | Starts the interactive shell loop (normally does not return); pass `NULL` to enable built-in commands only |
| `void msh_set_prompt(char *str)` | Sets the command prompt string (caller must keep the string lifetime valid) |
| `int msh_get_cmdline(char *cmdline)` | Reads one edited command line (buffer must be at least `MSH_CMDLINE_CHAR_MAX` bytes) |
| `const char *msh_parse_line(const char *cmdline, char *argvbuf, int *pargc, char **pargv)` | Tokenizes a single command line into `argc`/`argv` |
| `int msh_do_command(const msh_command_entry *cmdp, int argc, const char **argv)` | Looks up and executes a command from the given table |
| `msh_declare_command(name)` / `msh_define_help(name, desc, usage)` / `msh_define_command(name)` | Helper macros for declaring and defining custom commands |

## Registering Custom Commands

```c
#include <cli/cli_shell.h>

static int cmd_hello(int argc, const char **argv)
{
    uart_printf("Hello from SyterKit CLI! argc=%d\n", argc);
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
