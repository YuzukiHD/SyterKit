---
title: Virtual Terminal (VT)
description: 8x16 bitmap ANSI color virtual console on an XRGB8888 framebuffer with early log replay and zero-copy hardware scrolling
---

`core/vt.c` (`include/vt.h`) implements a bare-metal text console on top of an XRGB8888 framebuffer. When `CONFIG_VT` is enabled, characters sent to the log UART are mirrored onto the display with support for `printk()` ANSI color escape sequences.

## Architecture & Zero-Copy Scrolling

```mermaid
flowchart TB
    EARLY["Early boot (before vt_init)<br/>Characters buffered in early log ring<br/>(relocatable to safe memory via vt_set_memory)"] --> INIT["vt_init(&cfg)<br/>Bind XRGB8888 framebuffer and replay early logs"]
    INIT --> PARSE["vt_putc() / vt_write()<br/>Cross-call ANSI ESC state machine<br/>(16/256/24-bit color, bold, reverse, cursor, clear)"]
    PARSE --> DRAW["8x16 bitmap font rendering (integer scale supported)"]
    DRAW --> SCROLL{"set_origin configured and<br/>total_height > height?"}
    SCROLL -- Yes --> HW["Zero-copy scroll: advance viewport y_offset<br/>invoke set_origin(ctx, y_offset)"]
    SCROLL -- No --> SW["Software scroll by copying framebuffer rows upward"]
    HW --> FLUSH["vt_flush() flushes D-Cache for display engine scanout"]
    SW --> FLUSH
```

## Configuration Structure (`vt_config_t`)

```c
typedef struct {
    uintptr_t fb;            /* XRGB8888 framebuffer address (4 bytes/pixel, cache-flushable) */
    uint32_t width;          /* Visible width in pixels */
    uint32_t height;         /* Visible height in pixels */
    uint32_t stride;         /* Row stride in bytes */
    uint32_t total_height;   /* Total framebuffer height (0 = height; > height enables hardware scroll) */
    uint8_t scale;           /* Integer font scale factor (0 defaults to 1) */
    uint32_t fg;             /* Default foreground color (0xRRGGBB) */
    uint32_t bg;             /* Default background color (0xRRGGBB) */
    void (*set_origin)(void *ctx, uint32_t y_offset); /* Viewport scroll callback */
    void *ctx;
} vt_config_t;
```

## Core API (`include/vt.h`)

| Function Signature | Description |
| --- | --- |
| `void vt_set_memory(void *mem, size_t size)` | Relocates the early log buffer to a safe memory area before `vt_init()` (e.g., away from SRAM used during display initialization) |
| `int vt_init(const vt_config_t *cfg)` | Binds the framebuffer, clears the screen, and replays early logs; returns `0` on success |
| `void vt_deinit(void)` | Stops further rendering while leaving current framebuffer contents intact |
| `bool vt_is_ready(void)` | Returns whether the terminal has been initialized |
| `void vt_putc(char c)` / `void vt_write(const char *s, size_t len)` | Renders a single character or byte stream through the cross-call ANSI state machine |
| `void vt_clear(void)` / `void vt_flush(void)` | Clears the screen and resets cursor / flushes dirty pixels from D-Cache |
| `uint32_t vt_origin(void)` | Returns the current viewport top-row pixel offset (`fb + vt_origin() * stride`) |
| `uint32_t vt_cols(void)` / `uint32_t vt_rows(void)` | Queries the current terminal width in columns and height in rows |
