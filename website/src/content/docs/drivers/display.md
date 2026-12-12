---
title: Display 显示子系统驱动
description: 全志裸机显示管线 (DE / TCON / MIPI-DSI / Combo-DPHY / RGB / LVDS / i8080 / Panel / Backlight) 完整架构与 API
---

`drivers/display/` 是 SyterKit 中最完整的图形显示子系统，涵盖 **Display Engine (DE UI 图层)**、**TCON (LCD/Top)**、**MIPI-DSI 主机**、**Combo DPHY**、**RGB / LVDS / i8080 MCU 接口**、**面板初始化序列引擎**以及 **PWM/GPIO 背光控制**，可直接对接 [VT 虚拟文本终端](/components/vt/) 或显示开机 Logo。

## 显示管线架构图

```mermaid
flowchart LR
    FB["DRAM/SRAM 帧缓冲<br/>(XRGB8888 / RGB565)"] --> DE["Display Engine (de-ui.c)<br/>allwinner,sunxi-de"]
    DE --> TCON["TCON-TOP & TCON-LCD<br/>allwinner,sunxi-tcon-top / tcon-lcd"]
    TCON --> RGB["并行 RGB<br/>allwinner,sunxi-rgb"]
    TCON --> I8080["MCU i8080<br/>allwinner,sunxi-i8080"]
    TCON --> LVDS["LVDS + Combo DPHY<br/>allwinner,sunxi-lvds"]
    TCON --> DSI["MIPI-DSI + Combo DPHY<br/>allwinner,sunxi-mipi-dsi / combo-dphy"]
    RGB --> PANEL["Panel 面板序列引擎<br/>allwinner,sunxi-panel"]
    I8080 --> PANEL
    LVDS --> PANEL
    DSI --> PANEL
    BL["Backlight 背光<br/>allwinner,sunxi-backlight"] --> PANEL
```

## 点亮屏幕标准流程

```mermaid
flowchart TD
    DT["1. display-dt.h 从编译期 DTS 读取<br/>sunxi_display_t 拓扑与时序"] --> INIT["2. sunxi_display_init(&disp)<br/>配置显示时钟、DE、TCON、DPHY、DSI 与面板上电序列"]
    INIT --> FB["3. sunxi_display_set_fb(&disp, addr, w, h, stride, fmt)<br/>绑定帧缓冲地址与像素格式"]
    FB --> EN["4. sunxi_display_enable(&disp)<br/>启动视频流输出并点亮背光"]
    EN --> TEST["(可选) sunxi_display_set_pattern() 输出彩条自检<br/>或 sunxi_display_poll() 触发 i8080 刷新"]
```

## Kconfig 配置选项

| 配置项 | 说明 |
| --- | --- |
| `CONFIG_DRIVER_DISPLAY` | 启用显示子系统核心（DE + TCON + Panel + Backlight） |
| `CONFIG_DRIVER_DISPLAY_RGB` | 启用并行 RGB 接口支持 |
| `CONFIG_DRIVER_DISPLAY_I8080` | 启用 MCU i8080 接口支持 |
| `CONFIG_DRIVER_DISPLAY_DSI` | 启用 MIPI-DSI 主机驱动 |
| `CONFIG_DRIVER_DISPLAY_LVDS` | 启用 LVDS 接口驱动 |
| `CONFIG_DRIVER_DISPLAY_DPHY` | 启用 Combo DPHY 物理层驱动 |

## 核心 API 参考 (`include/drivers/display/display.h`)

### 顶层统一控制 API
| 函数签名 | 说明 |
| --- | --- |
| `int sunxi_display_init(sunxi_display_t *disp)` | 初始化整条显示管线（时钟、复位、TCON、PHY/接口、DE） |
| `int sunxi_display_set_fb(sunxi_display_t *disp, uintptr_t addr, uint32_t width, uint32_t height, uint32_t stride, sunxi_de_format_t fmt)` | 配置 UI 图层帧缓冲地址、分辨率、跨度与像素格式 |
| `int sunxi_display_enable(sunxi_display_t *disp)` | 开启显示输出、执行面板初始化序列并打开背光 |
| `void sunxi_display_disable(sunxi_display_t *disp)` | 关闭背光、停止 TCON/DE 并下电面板 |
| `int sunxi_display_set_pattern(sunxi_display_t *disp, sunxi_tcon_pattern_t pattern)` | 启用 TCON 硬件测试彩条/灰阶/纯色图样 |
| `int sunxi_display_poll(sunxi_display_t *disp)` | 轮询/触发单帧刷新（适用于 i8080 / Command Mode） |
| `void sunxi_display_dump(sunxi_display_t *disp)` | 转储 DE、TCON、DSI、DPHY 关键寄存器状态 |

### 底层子模块 API
- **Display Engine (`de`)**：`sunxi_de_init()`、`sunxi_de_ui_set_fb()`、`sunxi_de_enable()`、`sunxi_de_deinit()`、`sunxi_de_dump()`
- **TCON (`tcon`)**：`sunxi_tcon_prepare()`、`sunxi_tcon_enable()`、`sunxi_tcon_disable()`、`sunxi_tcon_set_pattern()`、`sunxi_tcon_check_underflow()`、`sunxi_tcon_get_line()`、`sunxi_tcon_trigger()`、`sunxi_tcon_cpu_write()`
- **MIPI-DSI (`dsi`)**：`sunxi_dsi_prepare()`、`sunxi_dsi_start_video()`、`sunxi_dsi_stop_video()`、`sunxi_dsi_dcs_write()`、`sunxi_dsi_generic_write()`、`sunxi_dsi_frame_start()`
- **Combo DPHY (`dphy`)**：`sunxi_dphy_power_on/off()`、`sunxi_dphy_dsi_enable/disable()`、`sunxi_dphy_lvds_enable/disable()`
- **Panel & Backlight**：`sunxi_panel_run_seq()`、`sunxi_panel_run_seq_i8080()`、`sunxi_backlight_set()`
