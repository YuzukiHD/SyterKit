---
title: 虚拟文本终端 (VT)
description: 基于 XRGB8888 帧缓冲的 8x16 点阵 ANSI 彩色虚拟控制台，支持早期日志回放与零拷贝硬件滚屏
---

`core/vt.c`（`include/vt.h`）实现了一个运行在 XRGB8888 帧缓冲上的裸机文本控制台。开启 `CONFIG_VT` 后，所有发往日志串口的字符都会自动镜像绘制到屏幕上，完整支持 `printk()` 的 ANSI 彩色转义序列。

## 工作机制与零拷贝滚屏

```mermaid
flowchart TB
    EARLY["早期启动阶段 (vt_init 之前)<br/>字符暂存于早期缓冲区<br/>(可经 vt_set_memory 迁移至安全内存)"] --> INIT["vt_init(&cfg)<br/>绑定 XRGB8888 帧缓冲并回放早期日志"]
    INIT --> PARSE["vt_putc() / vt_write()<br/>跨调用状态机解析 ANSI ESC 序列<br/>(16色/256色/24位真彩/粗体/反显/光标/清屏)"]
    PARSE --> DRAW["8x16 点阵字体渲染 (支持整数倍 scale)"]
    DRAW --> SCROLL{"是否配置 set_origin 且<br/>total_height > height?"}
    SCROLL -- 是 --> HW["零拷贝滚屏: 移动显示窗口 y_offset<br/>回调 set_origin(ctx, y_offset)"]
    SCROLL -- 否 --> SW["软件向上搬移显存行"]
    HW --> FLUSH["vt_flush() 刷出 D-Cache 供 DE 显示"]
    SW --> FLUSH
```

## 配置结构体 (`vt_config_t`)

```c
typedef struct {
    uintptr_t fb;            /* XRGB8888 帧缓冲地址（4 字节/像素，需支持 Cache Flush） */
    uint32_t width;          /* 可视宽度（像素） */
    uint32_t height;         /* 可视高度（像素） */
    uint32_t stride;         /* 每行字节跨度 */
    uint32_t total_height;   /* 帧缓冲总高度（0 表示等于 height；大于 height 时可硬件滚屏） */
    uint8_t scale;           /* 字体整数缩放倍数（0 默认为 1） */
    uint32_t fg;             /* 默认前景色 0xRRGGBB */
    uint32_t bg;             /* 默认背景色 0xRRGGBB */
    void (*set_origin)(void *ctx, uint32_t y_offset); /* 窗口滚动回调 */
    void *ctx;
} vt_config_t;
```

## 核心 API (`include/vt.h`)

| 函数签名 | 说明 |
| --- | --- |
| `void vt_set_memory(void *mem, size_t size)` | 在 `vt_init()` 前将早期日志缓存迁移至安全内存区（如避开显示初始化占用的 SRAM） |
| `int vt_init(const vt_config_t *cfg)` | 绑定帧缓冲、清屏并回放早期日志；成功返回 `0` |
| `void vt_deinit(void)` | 停止后续绘制（保留当前显存内容） |
| `bool vt_is_ready(void)` | 查询终端是否已完成初始化 |
| `void vt_putc(char c)` / `void vt_write(const char *s, size_t len)` | 绘制单个字符或字节流（内置跨调用 ANSI 状态机） |
| `void vt_clear(void)` / `void vt_flush(void)` | 清屏复位光标 / 将脏像素刷出 D-Cache |
| `uint32_t vt_origin(void)` | 返回当前显示窗口首行像素偏移（`fb + vt_origin() * stride`） |
| `uint32_t vt_cols(void)` / `uint32_t vt_rows(void)` | 查询当前终端字符列数与行数 |
