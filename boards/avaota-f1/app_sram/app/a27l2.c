/* SPDX-License-Identifier: GPL-2.0+ */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <types.h>
#include <io.h>
#include <log.h>
#include <timer.h>
#include <cache.h>

#include <cli/cli.h>
#include <cli/cli_shell.h>

#include <drivers/clk/sun300iw1/reg.h>
#include <drivers/remoteproc/remoteproc.h>
#include <dt-bindings/soc/sun300iw1.h>
#include <dt-compatible/remoteproc-dt.h>

#include "a27l2_test.h"

extern const uint8_t a27l2_payload_start[];
extern const uint8_t a27l2_payload_end[];

static bool a27l2_running(void)
{
	return (read32(SUNXI_CCU_APP_BASE + BUS_Reset1_REG) & BUS_Reset1_REG_A27_RSTN_SW_CLEAR_MASK) != 0U;
}

static int a27l2_jump(uintptr_t entry)
{
	sunxi_remoteproc_t a27l2;

	if (a27l2_running()) {
		pr_err("A27L2: already running, reset the board first\n");
		return 1;
	}

	if (sunxi_remoteproc_dt_read_alias(&a27l2, "a27l2", NULL) != DRIVER_OK) {
		pr_err("A27L2: invalid devicetree configuration\n");
		return 1;
	}
	a27l2.entry = entry;

	pr_info("A27L2: jump to 0x%08x\n", (uint32_t)entry);
	if (sunxi_remoteproc_start(&a27l2) != DRIVER_OK) {
		pr_err("A27L2: start failed\n");
		return 1;
	}
	return 0;
}

static int a27l2_test(void)
{
	const size_t size = (size_t)(a27l2_payload_end - a27l2_payload_start);
	const uintptr_t report = A27L2_TEST_REPORT_ADDR;
	uint32_t start, beat, cycles;

	/* do not overwrite memory a running core may be executing from */
	if (a27l2_running()) {
		pr_err("A27L2: already running, reset the board first\n");
		return 1;
	}

	memcpy((void *)A27L2_TEST_LOAD_ADDR, a27l2_payload_start, size);
	memset((void *)report, 0, 64);
	flush_dcache_range(A27L2_TEST_LOAD_ADDR, A27L2_TEST_LOAD_ADDR + size);
	flush_dcache_range(report, report + 64);

	if (a27l2_jump(A27L2_TEST_LOAD_ADDR) != 0)
		return 1;

	start = time_ms();
	do {
		invalidate_dcache_range(report, report + 64);
		if (read32(report + A27L2_REPORT_MAGIC) == A27L2_TEST_MAGIC)
			break;
	} while (time_ms() - start < 500U);

	if (read32(report + A27L2_REPORT_MAGIC) != A27L2_TEST_MAGIC) {
		pr_err("A27L2: no answer from the test payload\n");
		return 1;
	}

	beat = read32(report + A27L2_REPORT_HEARTBEAT);
	cycles = read32(report + A27L2_REPORT_MCYCLE);
	mdelay(10);
	invalidate_dcache_range(report, report + 64);
	cycles = read32(report + A27L2_REPORT_MCYCLE) - cycles;
	pr_info("A27L2: mvendorid=0x%08x marchid=0x%08x misa=0x%08x hartid=%u\n",
		read32(report + A27L2_REPORT_MVENDORID), read32(report + A27L2_REPORT_MARCHID),
		read32(report + A27L2_REPORT_MISA), read32(report + A27L2_REPORT_MHARTID));
	if (read32(report + A27L2_REPORT_HEARTBEAT) == beat) {
		pr_err("A27L2: heartbeat stopped\n");
		return 1;
	}
	pr_info("A27L2: running at about %u MHz, heartbeat advancing\n", cycles / 10000U);
	return 0;
}

/* Show whether the test payload is still alive; the report block is only meaningful after "a27l2 test". */
static int a27l2_status(void)
{
	const uintptr_t report = A27L2_TEST_REPORT_ADDR;
	uint32_t beat;

	if (!a27l2_running()) {
		pr_info("A27L2: held in reset\n");
		return 0;
	}
	invalidate_dcache_range(report, report + 64);
	beat = read32(report + A27L2_REPORT_HEARTBEAT);
	mdelay(1);
	invalidate_dcache_range(report, report + 64);
	pr_info("A27L2: running, test heartbeat %s (0x%08x)\n",
		read32(report + A27L2_REPORT_HEARTBEAT) != beat ? "advancing" : "not advancing", beat);
	return 0;
}

msh_declare_command(a27l2);
msh_define_help(a27l2, "start the A27L2 core", "Usage: a27l2 <test|status|address>\n");
int cmd_a27l2(int argc, const char **argv)
{
	char *end;
	uintptr_t entry;

	if (argc != 2) {
		pr_err("Usage: a27l2 <test|status|address>\n");
		return 1;
	}
	if (strcmp(argv[1], "test") == 0)
		return a27l2_test();
	if (strcmp(argv[1], "status") == 0)
		return a27l2_status();

	entry = (uintptr_t)simple_strtoul(argv[1], &end, 0);
	if (end == argv[1] || *end != '\0' || entry == 0U || (entry & 1U) != 0U) {
		pr_err("A27L2: invalid address '%s'\n", argv[1]);
		return 1;
	}
	return a27l2_jump(entry);
}
