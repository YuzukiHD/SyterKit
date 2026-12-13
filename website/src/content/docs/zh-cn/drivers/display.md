---
title: Display 显示驱动与新增屏幕
description: 裸机显示管线 (DE / TCON / RGB / LVDS / MIPI-DSI / i8080 / Panel / Backlight) 接口参考与新增屏幕实战
---

`drivers/display/` 驱动完整的裸机图形显示管线：Display Engine（DE 单 UI 图层直通）、Timing Controller（TCON LCD/Top）、MIPI-DSI Host、Combo D-PHY、RGB / LVDS / i8080 输出、面板命令序列执行器及 GPIO/PWM 背光控制，可直接对接 [VT 虚拟文本终端](/zh-cn/components/vt/) 或自定义帧缓冲。

## 显示管线架构

```mermaid
flowchart LR
    FB["DRAM/PSRAM 帧缓冲<br/>(XRGB8888 / RGB565)"] --> DE["Display Engine (de-ui.c)<br/>allwinner,sunxi-de"]
    DE --> TCON["TCON-TOP & TCON-LCD<br/>allwinner,sunxi-tcon-top / tcon-lcd"]
    TCON --> RGB["并行 RGB<br/>allwinner,sunxi-rgb"]
    TCON --> I8080["MCU i8080<br/>allwinner,sunxi-i8080"]
    TCON --> LVDS["LVDS + Combo D-PHY<br/>allwinner,sunxi-lvds"]
    TCON --> DSI["MIPI-DSI + Combo D-PHY<br/>allwinner,sunxi-mipi-dsi / combo-dphy"]
    RGB --> PANEL["Panel 面板序列引擎<br/>allwinner,sunxi-panel"]
    I8080 --> PANEL
    LVDS --> PANEL
    DSI --> PANEL
    BL["Backlight 背光 (GPIO / PWM)<br/>allwinner,sunxi-backlight"] --> PANEL
```

## 点屏流程

```mermaid
flowchart TD
    DT["1. sunxi_display_dt_read_alias(&disp, 'display0')<br/>读取拓扑、时序、引脚与初始化序列"] --> INIT["2. sunxi_display_init(&disp)<br/>配置时钟、DE、TCON、D-PHY/DSI 并执行上电与初始化序列"]
    INIT --> PAT["3. (可选) sunxi_display_set_pattern()<br/>先输出 TCON 硬件彩条确认链路正常"]
    PAT --> FB["4. flush_dcache_range() + sunxi_display_set_fb()<br/>刷出缓存并绑定帧缓冲地址、跨度与像素格式"]
    FB --> EN["5. sunxi_display_enable(&disp)<br/>启动视频流输出并开启背光"]
```

## 目录结构

| 路径 | 职责 |
| --- | --- |
| `drivers/display/display.c`, `display-clk.c` | 顶层通路初始化/开关时序；总线门控、复位、模块时钟及 `PLL_VIDEO` / `PLL_PERI` 辅助函数 |
| `drivers/display/tcon/` | TCON LCD（HV RGB、LVDS、MIPI-DSI 视频/命令模式、i8080 CPU 接口）与 TCON Top |
| `drivers/display/de/`, `dsi/`, `dphy/` | DE 单层直通、MIPI-DSI Host、Combo D-PHY（DSI 与 LVDS 共用） |
| `drivers/display/panel/`, `backlight/` | 屏幕命令序列执行器（GPIO、延时、DCS/Generic DSI、i8080）与 GPIO/PWM 背光 |
| `drivers/display/platform/<soc>/` | 各 SoC 专有寄存器布局、时钟树与胶水层（`soc.c`, `tcon.c`, `de.c`, `dsi.c`, `dphy.c`） |
| `dts/bindings/display/*.yaml` | 显示相关设备树 Schema |
| `dts/include/dt-bindings/display/sunxi-display.h` | 引脚、HV 模式、DSI 标志与面板命令序列宏 |
| `dts/include/dt-compatible/display-dt.h` | `display`、`panel`、`backlight` 及输出节点的编译期设备树读取函数 |

## Kconfig 配置选项

| 配置项 | 说明 |
| --- | --- |
| `CONFIG_DRIVER_DISPLAY` | 启用显示子系统核心（DE + TCON + Panel + Backlight） |
| `CONFIG_DRIVER_DISPLAY_RGB` | 启用并行/串行 RGB 输出 |
| `CONFIG_DRIVER_DISPLAY_I8080` | 启用 MCU i8080（TCON CPU 接口）输出 |
| `CONFIG_DRIVER_DISPLAY_DSI` | 启用 MIPI-DSI 主机驱动（自动选中 `CONFIG_DRIVER_DISPLAY_DPHY`） |
| `CONFIG_DRIVER_DISPLAY_LVDS` | 启用 LVDS 输出（自动选中 `CONFIG_DRIVER_DISPLAY_DPHY`） |
| `CONFIG_DRIVER_DISPLAY_DPHY` | Combo D-PHY 物理层驱动（DSI 与 LVDS 共用） |

## 接口参考

- **头文件**：`<drivers/display/display.h>`、`<dt-compatible/display-dt.h>`、`<cache.h>`

### 顶层通路接口（`sunxi_display_t`）

| 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- |
| `int sunxi_display_dt_read_alias(sunxi_display_t *disp, const char *alias)` | `alias` `[in]`：指向 `allwinner,sunxi-display` 节点的设备树别名（如 `"display0"`）。 | `disp` `[out]`：填充 DE、TCON、可选 TCON Top、输出接口、可选 D-PHY、屏幕、背光和引脚配置。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int sunxi_display_dt_read_config(sunxi_display_t *disp, int node)` | `node` `[in]`：编译期设备树节点偏移。 | `disp` `[out]`。返回 `DRIVER_OK` 或 `DRIVER_ERROR_INVALID`。 |
| `int sunxi_display_init(sunxi_display_t *disp)` | `disp` `[in,out]`：已由设备树填充的显示通路实例。 | 成功返回 `DRIVER_OK`，失败返回负值。完成 SoC 初始化、引脚复用、DE/TCON/D-PHY/DSI/LVDS 上电，并执行 `power-on-sequence` 与 `init-sequence`（此时背光与输出尚未开启）。 |
| `int sunxi_display_set_fb(sunxi_display_t *disp, uintptr_t addr, uint32_t width, uint32_t height, uint32_t stride_bytes, sunxi_de_format_t fmt)` | `disp` `[in,out]`；`addr` `[in]`：帧缓冲物理地址；`width`、`height` `[in]`：像素尺寸；`stride_bytes` `[in]`：单行字节跨度；`fmt` `[in]`：`SUNXI_DE_FMT_ARGB8888`、`SUNXI_DE_FMT_XRGB8888`、`SUNXI_DE_FMT_RGB888` 或 `SUNXI_DE_FMT_RGB565`。 | 成功返回 `DRIVER_OK`，失败返回负值。调用前须对帧缓冲执行 `flush_dcache_range()` 刷出缓存。支持运行期动态调用（翻页/卷屏）。 |
| `int sunxi_display_enable(sunxi_display_t *disp)` | `disp` `[in,out]`：已初始化的显示通路。 | 成功返回 `DRIVER_OK`，失败返回负值。开启 DE 图层、TCON 输出、DSI HS 视频流（若为 DSI），延时 `enable-delay-ms` 后点亮背光。 |
| `void sunxi_display_disable(sunxi_display_t *disp)` | `disp` `[in,out]`：运行中的显示通路。 | 无。关闭背光、停止视频流/TCON/DE，并执行 `exit-sequence` 与 `power-off-sequence`。 |
| `int sunxi_display_set_pattern(sunxi_display_t *disp, sunxi_tcon_pattern_t pattern)` | `disp` `[in]`；`pattern` `[in]`：`SUNXI_TCON_PATTERN_NONE`（DE 像素）、`COLORBAR`、`GRAYSCALE`、`BLACK_WHITE`、`BLACK`、`WHITE`、`GRID`。 | 成功返回 `DRIVER_OK`，失败返回负值。输出 TCON 硬件测试图样，不依赖 DE 与内存帧缓冲。 |
| `int sunxi_display_poll(sunxi_display_t *disp)` | `disp` `[in,out]`：运行中的显示通路。 | 触发了一帧刷新时返回 `1`（仅 DSI 命令模式或 i8080 触发模式），否则返回 `0`。上述模式下需每帧至少轮询一次。 |
| `void sunxi_display_dump(sunxi_display_t *disp)` | `disp` `[in]`：显示通路实例。 | 无。通过 `printk` 打印 DE、TCON、DSI、D-PHY 寄存器状态。 |

### 子模块底层接口

| 子模块 | 函数 | 输入 | 输出 / 返回值 |
| --- | --- | --- | --- |
| **DE** | `sunxi_de_init(de, w, h)` / `sunxi_de_ui_set_fb(de, addr, w, h, stride, fmt)` / `sunxi_de_enable(de, on)` / `sunxi_de_deinit(de)` / `sunxi_de_dump(de)` | `de` `[in,out]`、宽高、帧缓冲地址/跨度/格式、`on` `[in]`。 | 成功返回 `0`，失败返回负值（`deinit`/`dump` 无返回值）。 |
| **TCON** | `sunxi_tcon_prepare(tcon, iface, t, bus, cfg)` / `sunxi_tcon_enable` / `sunxi_tcon_disable` / `sunxi_tcon_unprepare` / `sunxi_tcon_set_pattern` / `sunxi_tcon_dump` | `tcon` `[in,out]`、`iface`（`SUNXI_DISP_IF_*`）、时序 `t`、总线格式 `bus`、接口配置 `cfg`。 | 成功返回 `0`，失败返回负值。 |
| **TCON 状态与 CPU 接口** | `sunxi_tcon_check_underflow(tcon)` / `sunxi_tcon_get_line(tcon)` / `sunxi_tcon_frame_flag(tcon)` / `sunxi_tcon_trigger(tcon)` / `sunxi_tcon_cpu_write(tcon, is_data, value)` | `tcon` `[in]`；`cpu_write` 的 `is_data`（`false` 为命令，`true` 为参数）与 `value` `[in]`。 | 欠载标志 `bool` / 当前扫描行号 `uint32_t` / 帧标志 `bool` / 无 / `0` 或负值。 |
| **MIPI-DSI** | `sunxi_dsi_prepare(dsi, panel)` / `sunxi_dsi_start_video` / `sunxi_dsi_stop_video` / `sunxi_dsi_unprepare` / `sunxi_dsi_frame_start` / `sunxi_dsi_dump` | `dsi` `[in,out]`、`panel` `[in]`。 | 成功返回 `0`（`frame_start` 返回 `bool`，链路忙时为 `false`）。`prepare` 后数据线保持 LP-11 状态供下发初始化命令。 |
| **MIPI-DSI 命令** | `sunxi_dsi_dcs_write(dsi, cmd, data, len)` / `sunxi_dsi_generic_write(dsi, data, len)` | `dsi` `[in]`；`cmd` `[in]`：DCS 命令字；`data` `[in]`：参数数组；`len` `[in]`：参数长度。 | 成功返回 `0`（或读取字节数），失败返回负值。 |
| **Combo D-PHY** | `sunxi_dphy_power_on` / `power_off` / `lvds_enable(phy, dual_link)` / `lvds_disable` / `dsi_enable(phy, cfg, &hs_clk_hz)` / `dsi_disable` / `dump` | `phy` `[in,out]`、`dual_link` `[in]`、`cfg`（`sunxi_dphy_dsi_cfg_t`）。 | `hs_clk_hz` `[out]`（实际 HS 时钟频率 Hz）。成功返回 `0`，失败返回负值。 |
| **屏幕序列** | `sunxi_panel_run_seq(panel, seq, dsi)` / `sunxi_panel_run_seq_i8080(panel, seq, tcon)` | `panel` `[in]`；`seq` `[in]`：命令数组；`dsi` 或 `tcon` `[in]`（无对应命令时可为 `NULL`）。 | 成功返回 `0`，失败返回负值。 |
| **背光** | `sunxi_backlight_set(sunxi_backlight_t *bl, bool on)` | `bl` `[in,out]`：GPIO 或 PWM 背光实例；`on` `[in]`：`true` 按 `bl->level` 百分比开启，`false` 关闭。 | 成功返回 `0`，失败返回负值。 |
| **显示时钟** | `sunxi_disp_res_bus_enable(res, on)` / `sunxi_disp_modclk_set(clk, res, desc, rate_hz)` / `sunxi_disp_modclk_gate(res, on)` / `sunxi_disp_modclk_get(clk, res, desc)` / `sunxi_disp_src_rate(clk, src)` | 时钟树 `clk`、模块资源 `res`、分频描述 `desc`、目标频率 `rate_hz`。 | 实际生效或测得的频率（Hz），出错返回 `0`。 |

---

## 实战示例：新增一块屏幕

在已有板级支持下新增屏幕通常**无需修改任何 C 驱动代码**。只需在 `board.dts` 中编写屏幕时序、初始化序列、背光和输出接口配置，启用对应的 Kconfig 选项，先用 TCON 硬件彩条验证链路，再切到内存帧缓冲。

### 第一步：计算屏幕时序与像素时钟

从屏幕规格书整理时序参数：

- 有效分辨率：`hactive`、`vactive`
- 水平消隐：`hsync-len`、`hfront-porch`、`hback-porch`
- 垂直消隐：`vsync-len`、`vfront-porch`、`vback-porch`
- 信号极性：`hsync-active`、`vsync-active`、`de-active`、`pixelclk-active`（`0` 为低有效/下降沿，`1` 为高有效/上升沿）

按公式计算像素时钟 `clock-frequency`（Hz）：

```text
htotal = hactive + hfront-porch + hsync-len + hback-porch
vtotal = vactive + vfront-porch + vsync-len + vback-porch
clock-frequency = htotal * vtotal * 刷新率(Hz)
```

以 `800 x 1280 @ 60 Hz` 屏幕为例（`hsync=16, hfp=40, hbp=40`，`vsync=4, vfp=16, vbp=16`）：

```text
htotal = 896, vtotal = 1316
clock-frequency = 896 * 1316 * 60 = 70,748,160 Hz（填 70750000）
```

MIPI-DSI 屏幕需核对单通道高速速率：`lane_bps = clock-frequency * bpp / dsi_lanes`，确保位于屏幕 IC 与 SoC D-PHY 支持范围内（常见为 80 Mbps 至 1 Gbps/Lane）。

### 第二步：命令序列宏与 DSI 标志

在 `board.dts` 顶部包含 `<dt-bindings/display/sunxi-display.h>`。`power-on-sequence`、`init-sequence`、`exit-sequence`、`power-off-sequence` 与 `vsync-sequence` 均由以下宏拼接而成：

| 宏 | 参数 | 行为 |
| --- | --- | --- |
| `SUNXI_PIN(bank, n)` | `bank`（`SUNXI_GPIO_PORT_A`..），引脚号 `n`（`0..31`） | 计算全局引脚编号供 `SUNXI_CMD_GPIO` 使用。面板节点须同时声明 `allwinner,gpio-controller = <&pio>;`。 |
| `SUNXI_CMD_GPIO(pin, level)` | `pin`（来自 `SUNXI_PIN`），`level`（`0` 或 `1`） | 将引脚设为 `GPIO_OUTPUT` 并输出对应电平。 |
| `SUNXI_CMD_DELAY(ms)` | `ms`：延时毫秒数 | 阻塞延时 `ms` 毫秒。 |
| `SUNXI_CMD_DCS(ms, n, bytes)` | `ms`：发送后延时；`n`：总字节数；`bytes`：空格分隔的十六进制字节 | 发送 MIPI-DSI DCS 写命令（第 1 字节为命令字，其余为参数），发送后延时 `ms` ms。 |
| `SUNXI_CMD_GENERIC(ms, n, bytes)` | `ms`：发送后延时；`n`：字节数；`bytes`：数据字节 | 发送 MIPI-DSI Generic 写命令，发送后延时 `ms` ms。 |
| `SUNXI_CMD_I8080(ms, n, words)` | `ms`：发送后延时；`n`：字数；`words`：第 1 字为命令索引，其余为参数 | 通过 TCON CPU 接口发送 i8080 命令与参数，发送后延时 `ms` ms。 |

MIPI-DSI 模式标志（`allwinner,dsi-mode-flags`，按位或组合）：
- `SUNXI_DSI_MODE_VIDEO`（不设此位则为 DSI 命令模式）
- `SUNXI_DSI_MODE_VIDEO_BURST` / `SUNXI_DSI_MODE_VIDEO_SYNC_PULSE`
- `SUNXI_DSI_MODE_LPM`（在 LP 模式下发送初始化/退出命令）
- `SUNXI_DSI_CLOCK_NON_CONTINUOUS` / `SUNXI_DSI_MODE_NO_EOT_PACKET`

### 第三步：在 `board.dts` 中添加屏幕与输出节点

完整实板参考见 `boards/yuzukineko/board.dts`（`panel_dsi`、`dsi0`、`backlight0`、`display0`）。以下给出 4 类接口的完整模板。

#### 示例 A：新增 MIPI-DSI 屏幕（800x1280，4-Lane 视频模式）

```c
&pio {
	dsi_pins: dsi-pins {
		allwinner,pins =
			<SUNXI_GPIO_PORT_D 12 4>, <SUNXI_GPIO_PORT_D 13 4>,
			<SUNXI_GPIO_PORT_D 14 4>, <SUNXI_GPIO_PORT_D 15 4>,
			<SUNXI_GPIO_PORT_D 16 4>, <SUNXI_GPIO_PORT_D 17 4>,
			<SUNXI_GPIO_PORT_D 18 4>, <SUNXI_GPIO_PORT_D 19 4>,
			<SUNXI_GPIO_PORT_D 20 4>, <SUNXI_GPIO_PORT_D 21 4>;
	};
};

panel_my800x1280: panel-my800x1280 {
	compatible = "allwinner,sunxi-panel";
	allwinner,gpio-controller = <&pio>;

	clock-frequency = <70750000>;
	hactive = <800>;
	vactive = <1280>;
	hsync-len = <16>;
	hfront-porch = <40>;
	hback-porch = <40>;
	vsync-len = <4>;
	vfront-porch = <16>;
	vback-porch = <16>;
	hsync-active = <0>;
	vsync-active = <0>;
	de-active = <1>;
	pixelclk-active = <1>;
	width-mm = <108>;
	height-mm = <172>;

	allwinner,bus-format = "rgb888";
	allwinner,dsi-lanes = <4>;
	allwinner,dsi-channel = <0>;
	allwinner,dsi-format = "rgb888";
	allwinner,dsi-mode-flags = <(SUNXI_DSI_MODE_VIDEO |
				     SUNXI_DSI_MODE_VIDEO_SYNC_PULSE |
				     SUNXI_DSI_MODE_LPM)>;
	enable-delay-ms = <20>;

	/* PD9 为屏幕低电平复位引脚 */
	power-on-sequence = <
		SUNXI_CMD_GPIO(SUNXI_PIN(SUNXI_GPIO_PORT_D, 9), 1)
		SUNXI_CMD_DELAY(20)
		SUNXI_CMD_GPIO(SUNXI_PIN(SUNXI_GPIO_PORT_D, 9), 0)
		SUNXI_CMD_DELAY(20)
		SUNXI_CMD_GPIO(SUNXI_PIN(SUNXI_GPIO_PORT_D, 9), 1)
		SUNXI_CMD_DELAY(120)
	>;

	init-sequence = <
		SUNXI_CMD_DCS(0, 4, 0xFF 0x98 0x81 0x03)
		SUNXI_CMD_DCS(0, 2, 0x01 0x00)
		SUNXI_CMD_DCS(0, 4, 0xFF 0x98 0x81 0x00)
		SUNXI_CMD_DCS(0, 2, 0x35 0x00) /* 开启 TE */
		SUNXI_CMD_DCS(120, 1, 0x11)    /* Sleep Out，等待 120 ms */
		SUNXI_CMD_DCS(20, 1, 0x29)     /* Display On，等待 20 ms */
	>;

	exit-sequence = <
		SUNXI_CMD_DCS(20, 1, 0x28)
		SUNXI_CMD_DCS(120, 1, 0x10)
	>;

	power-off-sequence = <
		SUNXI_CMD_GPIO(SUNXI_PIN(SUNXI_GPIO_PORT_D, 9), 0)
	>;
	status = "okay";
};

display0: display-subsystem {
	compatible = "allwinner,sunxi-display";
	allwinner,variant = "sun252iw2";
	allwinner,pll-video = <(SUNXI_CCU_BASE + 0x40)>;
	allwinner,pll-peri = <(SUNXI_CCU_BASE + 0x20)>;
	allwinner,de = <&de0>;
	allwinner,tcon = <&tcon_lcd0>;
	allwinner,tcon-top = <&tcon_top0>;
	allwinner,output = <&dsi0>;
	allwinner,panel = <&panel_my800x1280>;
	allwinner,backlight = <&backlight0>;
	status = "okay";
};
```

#### 示例 B：新增并行 RGB 屏幕（1024x600，GPIO 背光）

```c
rgb0: rgb-output {
	compatible = "allwinner,sunxi-rgb";
	allwinner,hv-mode = <SUNXI_HV_PARALLEL_RGB>;
	allwinner,clk-phase = <0>;
	allwinner,drive-level = <3>;
	pinctrl-names = "default";
	pinctrl-0 = <&rgb_pins>;
	status = "okay";
};

backlight_gpio: backlight-gpio {
	compatible = "allwinner,sunxi-backlight";
	enable-gpios = <&pio SUNXI_GPIO_PORT_D 22 0>;
	allwinner,active-high = <1>;
	status = "okay";
};

panel_rgb_1024x600: panel-rgb {
	compatible = "allwinner,sunxi-panel";
	clock-frequency = <51200000>;
	hactive = <1024>;
	vactive = <600>;
	hsync-len = <20>;
	hfront-porch = <160>;
	hback-porch = <140>;
	vsync-len = <3>;
	vfront-porch = <12>;
	vback-porch = <20>;
	hsync-active = <0>;
	vsync-active = <0>;
	de-active = <1>;
	pixelclk-active = <0>;
	allwinner,bus-format = "rgb888"; /* 可选 "rgb666" / "rgb565" */
	status = "okay";
};
```

在 `display0` 中将 `allwinner,output`、`allwinner,panel` 与 `allwinner,backlight` 分别指向 `<&rgb0>`、`<&panel_rgb_1024x600>`、`<&backlight_gpio>`。

#### 示例 C：新增 LVDS 屏幕（1280x800，单通道 6-Bit）

```c
lvds0: lvds-output {
	compatible = "allwinner,sunxi-lvds";
	allwinner,phy = <&dphy0>;
	/* 可选：allwinner,dual-link; allwinner,jeida;（默认为 VESA） */
	allwinner,reset = <(SUNXI_CCU_BASE + 0xbac) 16>;
	pinctrl-names = "default";
	pinctrl-0 = <&lvds_pins>;
	status = "okay";
};

panel_lvds_1280x800: panel-lvds {
	compatible = "allwinner,sunxi-panel";
	clock-frequency = <71100000>;
	hactive = <1280>;
	vactive = <800>;
	hsync-len = <32>;
	hfront-porch = <48>;
	hback-porch = <80>;
	vsync-len = <6>;
	vfront-porch = <3>;
	vback-porch = <14>;
	allwinner,bus-format = "rgb666"; /* 8-bit LVDS 填 "rgb888" */
	status = "okay";
};
```

#### 示例 D：新增 i8080 MCU 屏幕（320x240，触发模式）

```c
i8080_0: i8080-output {
	compatible = "allwinner,sunxi-i8080";
	allwinner,cpu-mode = <14>; /* 8-bit 65K (RGB565)，详见 allwinner,sunxi-i8080.yaml */
	allwinner,cpu-trigger;     /* 由 sunxi_display_poll() 手动触发刷帧 */
	allwinner,cpu-te = <0>;    /* 0: 仅 TCON 计数器，1: 计数器+TE，2: 仅 TE 下降沿 */
	pinctrl-names = "default";
	pinctrl-0 = <&i8080_pins>;
	status = "okay";
};

panel_i8080_320x240: panel-i8080 {
	compatible = "allwinner,sunxi-panel";
	allwinner,gpio-controller = <&pio>;
	clock-frequency = <12000000>;
	hactive = <320>;
	vactive = <240>;
	hsync-len = <10>;
	hfront-porch = <10>;
	hback-porch = <10>;
	vsync-len = <4>;
	vfront-porch = <4>;
	vback-porch = <4>;
	allwinner,bus-format = "rgb565";

	power-on-sequence = <
		SUNXI_CMD_GPIO(SUNXI_PIN(SUNXI_GPIO_PORT_D, 9), 0)
		SUNXI_CMD_DELAY(20)
		SUNXI_CMD_GPIO(SUNXI_PIN(SUNXI_GPIO_PORT_D, 9), 1)
		SUNXI_CMD_DELAY(120)
	>;
	init-sequence = <
		SUNXI_CMD_I8080(120, 1, 0x11)      /* Sleep Out */
		SUNXI_CMD_I8080(0,   2, 0x3A 0x55) /* COLMOD: 16-bit RGB565 */
		SUNXI_CMD_I8080(20,  1, 0x29)      /* Display On */
	>;
	vsync-sequence = <
		SUNXI_CMD_I8080(0, 1, 0x2C)        /* 每帧触发前自动发送写显存命令 */
	>;
	status = "okay";
};
```

### 第四步：启用 Kconfig 选项

```ini
CONFIG_DRIVER_DISPLAY=y
CONFIG_DRIVER_DISPLAY_DSI=y    # 自动选中 CONFIG_DRIVER_DISPLAY_DPHY
# CONFIG_DRIVER_DISPLAY_RGB=y
# CONFIG_DRIVER_DISPLAY_LVDS=y # 自动选中 CONFIG_DRIVER_DISPLAY_DPHY
# CONFIG_DRIVER_DISPLAY_I8080=y
```

### 第五步：应用点屏代码

先用 TCON 硬件彩条确认链路正常，再刷出数据缓存并切换为 DE 扫描帧缓冲：

```c
#include <cache.h>
#include <drivers/display/display.h>
#include <dt-compatible/display-dt.h>
#include <log.h>
#include <timer.h>

static void draw_color_bars(uint32_t *fb, uint32_t w, uint32_t h)
{
	static const uint32_t colors[8] = {
		0x00FFFFFF, 0x00FFFF00, 0x0000FFFF, 0x0000FF00,
		0x00FF00FF, 0x00FF0000, 0x000000FF, 0x00000000,
	};
	for (uint32_t y = 0; y < h; y++) {
		for (uint32_t x = 0; x < w; x++)
			fb[y * w + x] = colors[(x * 8U) / w];
	}
}

int bringup_new_panel(sunxi_display_t *disp, uintptr_t fb_phys)
{
	if (sunxi_display_dt_read_alias(disp, "display0") != DRIVER_OK) {
		pr_err("display: invalid DTS configuration\n");
		return DRIVER_ERROR_INVALID;
	}
	if (sunxi_display_init(disp) != DRIVER_OK) {
		pr_err("display: pipeline init failed\n");
		return -1;
	}

	uint32_t w = disp->panel.timing.hactive;
	uint32_t h = disp->panel.timing.vactive;
	uint32_t stride = w * 4U; /* XRGB8888 每像素 4 字节 */

	/* 阶段 1：输出 TCON 硬件彩条验证链路与初始化 */
	sunxi_display_set_pattern(disp, SUNXI_TCON_PATTERN_COLORBAR);
	if (sunxi_display_enable(disp) != DRIVER_OK)
		return -1;
	mdelay(2000);

	/* 阶段 2：写入帧缓冲、刷出数据缓存、切回 DE 扫描输出 */
	draw_color_bars((uint32_t *)fb_phys, w, h);
	flush_dcache_range(fb_phys, fb_phys + (uintptr_t)stride * h);

	if (sunxi_display_set_fb(disp, fb_phys, w, h, stride, SUNXI_DE_FMT_XRGB8888) != DRIVER_OK)
		return -1;
	sunxi_display_set_pattern(disp, SUNXI_TCON_PATTERN_NONE);

	/*
	 * DSI 命令模式或 i8080 触发模式需定期轮询推帧：
	 *   while (running) {
	 *       sunxi_display_poll(disp);
	 *       mdelay(1);
	 *   }
	 */
	return DRIVER_OK;
}
```

接入虚拟文本终端（`vt`）的完整实板示例可参考 `boards/yuzukineko/app_sram/disp_test/main.c`。

## 调试要点与排查

- **数据缓存一致性**：DE 直接从物理内存读取像素。CPU 写完帧缓冲后务必调用 `flush_dcache_range(fb, fb + stride * height)`。
- **`sun252iw2` SRAM 地址冲突**：DE 寄存器组占用 `0x2b000` 以上的 SRAM，SRAM 镜像的代码、`.bss` 与栈需控制在 `0x2b000` 以下（如 `disp_test` 将 `sunxi_display_t` 与运行栈迁入 PSRAM）。
- **定位黑屏**：
  1. 先调用 `sunxi_display_set_pattern(disp, SUNXI_TCON_PATTERN_COLORBAR)`。彩条正常说明时钟、PHY、链路与初始化均无误，问题集中在 DE 地址、像素格式或缓存未刷出。
  2. 彩条也黑屏时，在 `init-sequence` 中开启屏幕 IC 自带 BIST（如 JD9168S 在 `DE 00` 后发送 `C2 30`），以此区分供电/复位/LP 命令与高速视频流问题。
  3. 调用 `sunxi_display_dump(disp)` 与 `sunxi_tcon_check_underflow(&disp->tcon)` 检查是否存在内存带宽欠载或 DE 模块时钟偏低。
- **DSI 要点**：DSI 面板不翻转 TCON 像素极性；LP 命令会使时钟通道退出 HS，`sunxi_dsi_start_video()` 会重新拉起高速时钟与数据通道；`sun252iw2` Combo D-PHY 固定使用 `allwinner,module-div = <4>`。
