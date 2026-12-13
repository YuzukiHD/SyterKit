---
title: Display Driver & Adding a New Panel
description: Bare-metal display pipeline (DE / TCON / RGB / LVDS / MIPI-DSI / i8080 / Panel / Backlight) API reference and step-by-step new-panel guide
---

`drivers/display/` drives the bare-metal graphics pipeline: Display Engine (DE single UI layer passthrough), Timing Controller (TCON LCD/Top), MIPI-DSI host, Combo D-PHY, RGB / LVDS / i8080 MCU outputs, a panel command sequence engine, and GPIO/PWM backlight control. It connects directly to the [Virtual Terminal (VT)](/components/vt/) or custom framebuffers.

## Pipeline Architecture

```mermaid
flowchart LR
    FB["DRAM/PSRAM Framebuffer<br/>(XRGB8888 / RGB565)"] --> DE["Display Engine (de-ui.c)<br/>allwinner,sunxi-de"]
    DE --> TCON["TCON-TOP & TCON-LCD<br/>allwinner,sunxi-tcon-top / tcon-lcd"]
    TCON --> RGB["Parallel RGB<br/>allwinner,sunxi-rgb"]
    TCON --> I8080["MCU i8080<br/>allwinner,sunxi-i8080"]
    TCON --> LVDS["LVDS + Combo D-PHY<br/>allwinner,sunxi-lvds"]
    TCON --> DSI["MIPI-DSI + Combo D-PHY<br/>allwinner,sunxi-mipi-dsi / combo-dphy"]
    RGB --> PANEL["Panel Sequence Engine<br/>allwinner,sunxi-panel"]
    I8080 --> PANEL
    LVDS --> PANEL
    DSI --> PANEL
    BL["Backlight (GPIO / PWM)<br/>allwinner,sunxi-backlight"] --> PANEL
```

## Bring-Up Flow

```mermaid
flowchart TD
    DT["1. sunxi_display_dt_read_alias(&disp, 'display0')<br/>Load topology, timings, pins, sequences"] --> INIT["2. sunxi_display_init(&disp)<br/>Clocks, DE, TCON, D-PHY/DSI, power-on & init seq"]
    INIT --> PAT["3. (Optional) sunxi_display_set_pattern()<br/>Verify clocks & link with TCON color bar"]
    PAT --> FB["4. flush_dcache_range() + sunxi_display_set_fb()<br/>Bind framebuffer address, stride, pixel format"]
    FB --> EN["5. sunxi_display_enable(&disp)<br/>Start video stream and turn on backlight"]
```

## Directory Layout

| Path | Role |
| --- | --- |
| `drivers/display/display.c`, `display-clk.c` | Top-level sequencing; bus gate/reset, module clock, and `PLL_VIDEO` / `PLL_PERI` helpers |
| `drivers/display/tcon/` | TCON LCD (HV RGB, LVDS, MIPI-DSI video/command, i8080 CPU interface) and TCON top |
| `drivers/display/de/`, `dsi/`, `dphy/` | DE UI passthrough, MIPI-DSI host, combo D-PHY (shared by DSI and LVDS) |
| `drivers/display/panel/`, `backlight/` | Panel command sequence runner (GPIO, delay, DCS/generic DSI, i8080) and GPIO/PWM backlight |
| `drivers/display/platform/<soc>/` | Per-SoC register layouts, clock trees, and glue (`soc.c`, `tcon.c`, `de.c`, `dsi.c`, `dphy.c`) |
| `dts/bindings/display/*.yaml` | Device-tree schemas for all display nodes |
| `dts/include/dt-bindings/display/sunxi-display.h` | DTS macros for pins, HV modes, DSI flags, and panel command sequences |
| `dts/include/dt-compatible/display-dt.h` | Compile-time DT readers for `display`, `panel`, `backlight`, and output nodes |

## Kconfig Options

| Option | Description |
| --- | --- |
| `CONFIG_DRIVER_DISPLAY` | Enable core display pipeline (DE + TCON + Panel + Backlight) |
| `CONFIG_DRIVER_DISPLAY_RGB` | Enable parallel/serial RGB output |
| `CONFIG_DRIVER_DISPLAY_I8080` | Enable MCU i8080 (TCON CPU interface) output |
| `CONFIG_DRIVER_DISPLAY_DSI` | Enable MIPI-DSI host (automatically selects `CONFIG_DRIVER_DISPLAY_DPHY`) |
| `CONFIG_DRIVER_DISPLAY_LVDS` | Enable LVDS output (automatically selects `CONFIG_DRIVER_DISPLAY_DPHY`) |
| `CONFIG_DRIVER_DISPLAY_DPHY` | Combo D-PHY physical layer (shared by DSI and LVDS) |

## API Reference

- **Headers**: `<drivers/display/display.h>`, `<dt-compatible/display-dt.h>`, `<cache.h>`

### Top-Level Pipeline API (`sunxi_display_t`)

| Function | Inputs | Outputs / Return |
| --- | --- | --- |
| `int sunxi_display_dt_read_alias(sunxi_display_t *disp, const char *alias)` | `alias` `[in]`: DTS alias pointing to an `allwinner,sunxi-display` node (e.g. `"display0"`). | `disp` `[out]`: populated pipeline (DE, TCON, optional TCON top, output, optional D-PHY, panel, backlight, pins). Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int sunxi_display_dt_read_config(sunxi_display_t *disp, int node)` | `node` `[in]`: compiled-DT node offset. | `disp` `[out]`. Returns `DRIVER_OK` or `DRIVER_ERROR_INVALID`. |
| `int sunxi_display_init(sunxi_display_t *disp)` | `disp` `[in,out]`: DT-populated pipeline. | `DRIVER_OK` on success, negative on error. Runs SoC glue init, configures output pins, brings up DE, TCON, D-PHY/DSI/LVDS, and runs `power-on-sequence` + `init-sequence` (output remains blank until enabled). |
| `int sunxi_display_set_fb(sunxi_display_t *disp, uintptr_t addr, uint32_t width, uint32_t height, uint32_t stride_bytes, sunxi_de_format_t fmt)` | `disp` `[in,out]`; `addr` `[in]`: framebuffer physical address; `width`, `height` `[in]`: pixels; `stride_bytes` `[in]`: bytes per scanline; `fmt` `[in]`: `SUNXI_DE_FMT_ARGB8888`, `SUNXI_DE_FMT_XRGB8888`, `SUNXI_DE_FMT_RGB888`, or `SUNXI_DE_FMT_RGB565`. | `DRIVER_OK` on success, negative on error. Caller **must** flush D-cache (`flush_dcache_range`) on the framebuffer before scanout. Safe to call while running (e.g. page flip / vertical pan). |
| `int sunxi_display_enable(sunxi_display_t *disp)` | `disp` `[in,out]`: initialized pipeline. | `DRIVER_OK` on success, negative on error. Enables DE UI layer, TCON output, DSI HS video (if DSI), waits `enable-delay-ms`, and turns on the backlight. |
| `void sunxi_display_disable(sunxi_display_t *disp)` | `disp` `[in,out]`: running pipeline. | None. Turns off backlight, stops video/TCON/DE, runs `exit-sequence` and `power-off-sequence`. |
| `int sunxi_display_set_pattern(sunxi_display_t *disp, sunxi_tcon_pattern_t pattern)` | `disp` `[in]`; `pattern` `[in]`: `SUNXI_TCON_PATTERN_NONE` (DE pixels), `COLORBAR`, `GRAYSCALE`, `BLACK_WHITE`, `BLACK`, `WHITE`, or `GRID`. | `DRIVER_OK` on success, negative on error. Displays a hardware TCON test pattern independent of DE/framebuffer memory. |
| `int sunxi_display_poll(sunxi_display_t *disp)` | `disp` `[in,out]`: running pipeline. | Returns `1` when a new frame was triggered (DSI command mode or i8080 trigger mode), `0` otherwise. Call at least once per frame in command/trigger modes. |
| `void sunxi_display_dump(sunxi_display_t *disp)` | `disp` `[in]`: pipeline instance. | None. Logs DE, TCON, DSI, and D-PHY register dumps via `printk`. |

### Sub-Block APIs

| Block | Functions | Inputs | Outputs / Return |
| --- | --- | --- | --- |
| **DE** | `sunxi_de_init(de, w, h)` / `sunxi_de_ui_set_fb(de, addr, w, h, stride, fmt)` / `sunxi_de_enable(de, on)` / `sunxi_de_deinit(de)` / `sunxi_de_dump(de)` | `de` `[in,out]`, dimensions, framebuffer address/stride/format, `on` `[in]`. | `0` (`DRIVER_OK`) on success, negative on error (`deinit`/`dump` return `void`). |
| **TCON** | `sunxi_tcon_prepare(tcon, iface, t, bus, cfg)` / `sunxi_tcon_enable` / `sunxi_tcon_disable` / `sunxi_tcon_unprepare` / `sunxi_tcon_set_pattern` / `sunxi_tcon_dump` | `tcon` `[in,out]`, `iface` (`SUNXI_DISP_IF_*`), timing `t`, bus format `bus`, interface config `cfg`. | `0` on success, negative on error. |
| **TCON Status & CPU I/F** | `sunxi_tcon_check_underflow(tcon)` / `sunxi_tcon_get_line(tcon)` / `sunxi_tcon_frame_flag(tcon)` / `sunxi_tcon_trigger(tcon)` / `sunxi_tcon_cpu_write(tcon, is_data, value)` | `tcon` `[in]`; for `cpu_write`: `is_data` (`false` = command index, `true` = parameter word), `value` `[in]`. | `bool` underflow / current scanline `uint32_t` / `bool` frame flag / `void` / `0` or negative error. |
| **MIPI-DSI** | `sunxi_dsi_prepare(dsi, panel)` / `sunxi_dsi_start_video` / `sunxi_dsi_stop_video` / `sunxi_dsi_unprepare` / `sunxi_dsi_frame_start` / `sunxi_dsi_dump` | `dsi` `[in,out]`, `panel` `[in]`. | `0` on success (`frame_start` returns `bool`: `false` if link is busy). After `prepare`, lanes stay in LP-11 for command transmission. |
| **MIPI-DSI Commands** | `sunxi_dsi_dcs_write(dsi, cmd, data, len)` / `sunxi_dsi_generic_write(dsi, data, len)` | `dsi` `[in]`; `cmd` `[in]`: DCS opcode; `data` `[in]`: payload bytes; `len` `[in]`: payload length. | `0` (or bytes read) on success, negative on error. |
| **Combo D-PHY** | `sunxi_dphy_power_on` / `power_off` / `lvds_enable(phy, dual_link)` / `lvds_disable` / `dsi_enable(phy, cfg, &hs_clk_hz)` / `dsi_disable` / `dump` | `phy` `[in,out]`, `dual_link` `[in]`, `cfg` (`sunxi_dphy_dsi_cfg_t`). | `hs_clk_hz` `[out]` (actual HS bit clock in Hz). Returns `0` on success, negative on error. |
| **Panel Sequences** | `sunxi_panel_run_seq(panel, seq, dsi)` / `sunxi_panel_run_seq_i8080(panel, seq, tcon)` | `panel` `[in]`; `seq` `[in]`: cell array; `dsi` or `tcon` `[in]` (may be `NULL` if unused). | `0` on success, negative on error. |
| **Backlight** | `sunxi_backlight_set(sunxi_backlight_t *bl, bool on)` | `bl` `[in,out]`: GPIO or PWM backlight descriptor; `on` `[in]`: `true` to enable at `bl->level` %, `false` to turn off. | `0` on success, negative on error. |
| **Display Clocks** | `sunxi_disp_res_bus_enable(res, on)` / `sunxi_disp_modclk_set(clk, res, desc, rate_hz)` / `sunxi_disp_modclk_gate(res, on)` / `sunxi_disp_modclk_get(clk, res, desc)` / `sunxi_disp_src_rate(clk, src)` | Clock tree `clk`, block resource `res`, divider descriptor `desc`, target `rate_hz`. | Achieved / measured clock rate in Hz (`0` on error). |

---

## Walkthrough: Adding a New Panel

Adding a new screen to a supported board requires **zero C driver changes**. You define the panel timings, init commands, backlight, and interface in your board's `board.dts`, enable the matching Kconfig option, and verify with TCON color bars before scanning out your framebuffer.

### Step 1: Calculate Panel Timings

Extract the timing table from your panel datasheet:

- Active resolution: `hactive`, `vactive`
- Horizontal blanking: `hsync-len`, `hfront-porch`, `hback-porch`
- Vertical blanking: `vsync-len`, `vfront-porch`, `vback-porch`
- Polarities: `hsync-active`, `vsync-active`, `de-active`, `pixelclk-active` (`0` = active low / falling edge, `1` = active high / rising edge)

Compute `clock-frequency` in Hz:

```text
htotal = hactive + hfront-porch + hsync-len + hback-porch
vtotal = vactive + vfront-porch + vsync-len + vback-porch
clock-frequency = htotal * vtotal * refresh_rate_hz
```

For an `800 x 1280 @ 60 Hz` panel with `hsync=16, hfp=40, hbp=40` (`htotal = 896`) and `vsync=4, vfp=16, vbp=16` (`vtotal = 1316`):

```text
clock-frequency = 896 * 1316 * 60 = 70,748,160 Hz (~70750000)
```

For MIPI-DSI panels, also verify per-lane HS bitrate: `lane_bps = clock-frequency * bpp / dsi_lanes` stays within panel IC and D-PHY limits (typically 80 Mbps to 1 Gbps per lane).

### Step 2: Command Sequence Macros & DSI Flags

Include `<dt-bindings/display/sunxi-display.h>` at the top of `board.dts`. Panel sequence properties (`power-on-sequence`, `init-sequence`, `exit-sequence`, `power-off-sequence`, `vsync-sequence`) are cell arrays built from:

| Macro | Arguments | Behavior |
| --- | --- | --- |
| `SUNXI_PIN(bank, n)` | `bank` (`SUNXI_GPIO_PORT_A`..), pin `n` (`0..31`) | Encodes a global pin index for `SUNXI_CMD_GPIO`. Requires `allwinner,gpio-controller = <&pio>;` on the panel node. |
| `SUNXI_CMD_GPIO(pin, level)` | `pin` from `SUNXI_PIN(...)`, `level` (`0` or `1`) | Sets pin to `GPIO_OUTPUT` and drives `level`. |
| `SUNXI_CMD_DELAY(ms)` | `ms`: delay in milliseconds | Blocks for `ms` milliseconds. |
| `SUNXI_CMD_DCS(ms, n, bytes)` | `ms`: post-command delay; `n`: total byte count; `bytes`: space-separated hex bytes | Sends a MIPI-DSI DCS write (1st byte = opcode, remaining `n-1` = params), then waits `ms` ms. |
| `SUNXI_CMD_GENERIC(ms, n, bytes)` | `ms`: post-command delay; `n`: byte count; `bytes`: payload | Sends a MIPI-DSI Generic write, then waits `ms` ms. |
| `SUNXI_CMD_I8080(ms, n, words)` | `ms`: post-command delay; `n`: word count; `words`: 1st word = command index, remaining = data | Sends an i8080 command + parameters through TCON CPU interface, then waits `ms` ms. |

MIPI-DSI mode flags (`allwinner,dsi-mode-flags`, bitwise OR):
- `SUNXI_DSI_MODE_VIDEO` (omit for DSI command mode)
- `SUNXI_DSI_MODE_VIDEO_BURST` / `SUNXI_DSI_MODE_VIDEO_SYNC_PULSE`
- `SUNXI_DSI_MODE_LPM` (send init/exit commands in Low-Power mode)
- `SUNXI_DSI_CLOCK_NON_CONTINUOUS` / `SUNXI_DSI_MODE_NO_EOT_PACKET`

### Step 3: Add the Panel & Output Nodes in `board.dts`

A full production example is in `boards/yuzukineko/board.dts` (`panel_dsi`, `dsi0`, `backlight0`, `display0`). Below are templates for all 4 supported interfaces.

#### Example A: MIPI-DSI Panel (800x1280, 4-Lane Video Mode)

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

	/* PD9 = active-low panel reset */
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
		SUNXI_CMD_DCS(0, 2, 0x35 0x00) /* TE on */
		SUNXI_CMD_DCS(120, 1, 0x11)    /* Sleep Out, wait 120 ms */
		SUNXI_CMD_DCS(20, 1, 0x29)     /* Display On, wait 20 ms */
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

#### Example B: Parallel RGB Panel (1024x600, GPIO Backlight)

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
	allwinner,bus-format = "rgb888"; /* or "rgb666" / "rgb565" */
	status = "okay";
};
```

Point `display0`'s `allwinner,output = <&rgb0>;`, `allwinner,panel = <&panel_rgb_1024x600>;`, and `allwinner,backlight = <&backlight_gpio>;`.

#### Example C: LVDS Panel (1280x800, Single-Link 6-Bit)

```c
lvds0: lvds-output {
	compatible = "allwinner,sunxi-lvds";
	allwinner,phy = <&dphy0>;
	/* Optional: allwinner,dual-link; allwinner,jeida; (default VESA) */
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
	allwinner,bus-format = "rgb666"; /* "rgb888" for 8-bit LVDS */
	status = "okay";
};
```

#### Example D: i8080 MCU Panel (320x240, Trigger Mode)

```c
i8080_0: i8080-output {
	compatible = "allwinner,sunxi-i8080";
	allwinner,cpu-mode = <14>; /* 8-bit 65K (RGB565); see allwinner,sunxi-i8080.yaml */
	allwinner,cpu-trigger;     /* Push frames via sunxi_display_poll() */
	allwinner,cpu-te = <0>;    /* 0: TCON counter, 1: counter+TE, 2: TE falling edge */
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
		SUNXI_CMD_I8080(0, 1, 0x2C)        /* RAMWR before every triggered frame */
	>;
	status = "okay";
};
```

### Step 4: Enable Kconfig Options

```ini
CONFIG_DRIVER_DISPLAY=y
CONFIG_DRIVER_DISPLAY_DSI=y    # auto-selects CONFIG_DRIVER_DISPLAY_DPHY
# CONFIG_DRIVER_DISPLAY_RGB=y
# CONFIG_DRIVER_DISPLAY_LVDS=y # auto-selects CONFIG_DRIVER_DISPLAY_DPHY
# CONFIG_DRIVER_DISPLAY_I8080=y
```

### Step 5: Application Bring-Up Code

Test with the TCON hardware color bar first, then flush D-cache and switch to DE framebuffer scanout:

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
	uint32_t stride = w * 4U; /* 4 bytes/pixel for XRGB8888 */

	/* Stage 1: Verify TCON + link + panel with hardware color bar */
	sunxi_display_set_pattern(disp, SUNXI_TCON_PATTERN_COLORBAR);
	if (sunxi_display_enable(disp) != DRIVER_OK)
		return -1;
	mdelay(2000);

	/* Stage 2: Draw into framebuffer, flush cache, switch to DE scanout */
	draw_color_bars((uint32_t *)fb_phys, w, h);
	flush_dcache_range(fb_phys, fb_phys + (uintptr_t)stride * h);

	if (sunxi_display_set_fb(disp, fb_phys, w, h, stride, SUNXI_DE_FMT_XRGB8888) != DRIVER_OK)
		return -1;
	sunxi_display_set_pattern(disp, SUNXI_TCON_PATTERN_NONE);

	/*
	 * For DSI command mode or i8080 trigger mode, poll regularly:
	 *   while (running) {
	 *       sunxi_display_poll(disp);
	 *       mdelay(1);
	 *   }
	 */
	return DRIVER_OK;
}
```

See `boards/yuzukineko/app_sram/disp_test/main.c` for a full example integrating a scrolling virtual console (`vt`).

## Bring-Up Checklist & Troubleshooting

- **Cache coherency**: DE reads physical RAM directly. Always call `flush_dcache_range(fb, fb + stride * height)` after CPU writes before scanout.
- **SRAM overlap on `sun252iw2`**: The DE register file occupies SRAM above `0x2b000`. SRAM-resident applications must keep code, `.bss`, and stack below `0x2b000` (or relocate `sunxi_display_t` and stack to PSRAM, as `disp_test` does).
- **Isolating black screens**:
  1. Run `sunxi_display_set_pattern(disp, SUNXI_TCON_PATTERN_COLORBAR)`. Clean color bars prove clocks, PHY, link, and panel init work; framebuffer glitches then point to DE address, format, or missing cache flush.
  2. If color bars stay black, enable panel BIST in `init-sequence` (e.g. `C2 30` after `DE 00` on JD9168S) to separate power/reset/LP command issues from HS video timing.
  3. Call `sunxi_display_dump(disp)` and `sunxi_tcon_check_underflow(&disp->tcon)` to detect memory bandwidth starvation or low DE clocks.
- **DSI specifics**: Leave TCON pixel polarity untouched for DSI; LP transfers drop the D-PHY clock lane out of HS (`sunxi_dsi_start_video()` restores HS clock + data lanes); Combo D-PHY on `sun252iw2` uses `allwinner,module-div = <4>`.
