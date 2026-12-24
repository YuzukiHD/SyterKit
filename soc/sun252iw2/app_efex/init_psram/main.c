/* SPDX-License-Identifier: GPL-2.0+ */

#include <dt-bindings/soc/sun252iw2.h>
#include <uart.h>

#include <common.h>
#include <drivers/clk/clk.h>
#include <drivers/psram/psram.h>
#include <drivers/serial/serial.h>
#include <efex.h>
#include <log.h>

static const sunxi_serial_t console = {
	.base = SUNXI_UART1_BASE,
	.id = 1,
	.uart_clk = {
		.gate_reg_base = SUNXI_CCU_BASE + 0x90c,
		.gate_reg_offset = 1,
		.rst_reg_base = SUNXI_CCU_BASE + 0x90c,
		.rst_reg_offset = 17,
		.parent_clk = 24000000,
	},
	.gpio_pin = {
		.gpio_tx = { .base = SUNXI_GPIO_BASE, .pin = GPIO_PIN(GPIO_PORTB, 0), .bank = GPIO_PORTB - GPIO_PORTA, .mux = 4 },
		.gpio_rx = { .base = SUNXI_GPIO_BASE, .pin = GPIO_PIN(GPIO_PORTB, 1), .bank = GPIO_PORTB - GPIO_PORTA, .mux = 4 },
	},
	.baud_rate = UART_BAUDRATE_115200,
	.parity = UART_PARITY_NO,
	.stop = UART_STOP_BIT_0,
	.dlen = UART_DLEN_8,
};

/*
 * Match the board's PSRAM profile: the "dram_para" table of the 32 MiB W958
 * part (see lpsram_para_t in include/drivers/psram/lpsram.h). The clock is
 * 252 MHz with the UI delay training result from dram_tpr10 = 0x051d0000
 * baked in: dram_tpr4 = 0x9c099c09 (RDQS center -28, WDQ center 9) and
 * dram_tpr10 = 0x851d0000 (bit 31 marks training done and skips the scan at
 * boot; bits 24/26 keep UI delay training and skip the DQ eye scan). The
 * VCC-PSRAM rail needs C7 2.2 uF + C25 2.2 uF for 252 MHz.
 */
static sunxi_psram_t psram = {
	.parameters = {
		[0] = 252U,		/* dram_clk (MHz) */
		[1] = 8U,		/* dram_type: W958 */
		[2] = 0x007bfffbU,	/* dram_zq */
		[3] = 0x0U,		/* dram_odt_en */
		[4] = 0x00000020U,	/* dram_para1: 32 MiB */
		[5] = 0x0U,		/* dram_para2 */
		[6] = 0x0U,		/* dram_mr0 */
		[7] = 0x0U,		/* dram_mr1 */
		[8] = 0x0U,		/* dram_mr2 */
		[9] = 0x0U,		/* dram_mr3 */
		/* [10]..[13]: dram_tpr0..dram_tpr3, 0 */
		[14] = 0x9c099c09U,	/* dram_tpr4: UI delay training result at 252 MHz */
		/* [15]..[19]: dram_tpr5..dram_tpr9, 0 */
		[20] = 0x851d0000U,	/* dram_tpr10: UI delay trained (bit31), training config bits 16/18/19/20/24/26 */
		[21] = 0x00ff44ffU,	/* dram_tpr11: RDQ window */
		/* [22], [23]: dram_tpr12, dram_tpr13, 0 */
	},
	.parameter_count = 32,
	.memory_base = SUNXI_PSRAM_BASE,
	.memory_size = 0x02000000U, /* the largest part; the driver sets the measured size */
};

int main(void)
{
	uart_dbg = console;
	efex_param_load(&(const struct efex_param_targets){
		.uart = &uart_dbg,
		.psram = &psram,
	});
	sunxi_serial_init(&uart_dbg);
	uart_log_console_ready();
	sunxi_clk_init();

	uint32_t psram_size = sunxi_psram_init(&psram);
	efex_param_report_psram(&psram, psram_size);
	if (psram_size == 0U) {
		pr_err("PSRAM: initialization failed\n");
		return -1;
	}

	return 0;
}
