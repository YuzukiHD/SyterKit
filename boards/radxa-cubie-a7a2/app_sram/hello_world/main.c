/* SPDX-License-Identifier: GPL-2.0+ */

#include <common.h>
#include <log.h>
#include <drivers/clk/clk.h>
#include <drivers/serial/serial.h>

int main(void)
{
	sunxi_clk_preinit();

	if (sunxi_serial_init_stdout() != 0)
		return -1;
	show_banner();
	pr_info("SyterKit SRAM application is running\n");
	return 0;
}
