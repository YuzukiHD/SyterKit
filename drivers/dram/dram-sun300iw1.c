/* SPDX-License-Identifier: GPL-2.0+ */
#define pr_fmt(fmt) "dram-sun300iw1: " fmt

#include <io.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <types.h>

#include <log.h>
#include <mmu.h>

#include <dt2c/driver.h>
#include <drivers/dram/dram.h>
#include <drivers/clk/sun300iw1/reg.h>
#include <drivers/dram/sun300iw1/reg.h>

#include <common.h>

#define DIV_ROUND_UP(a, b) (((a) + (b) - 1) / (b))

/* The generic DRAM DT binding carries timing data only.  Keep the
 * sun300iw1 register map and scratch-memory window in the SoC driver so a
 * zero-initialized board instance cannot silently skip DRAM training. */
/**
 * @brief Fill in default DRAM memory and register block addresses.
 * @details For a zero-initialized board instance, assigns the default DRAM
 *          memory window (0x80000000, 2 GiB) and the SoC base addresses and
 *          sizes for the CCU, AON CCU, MCTL COM/PHY, system control, PRCM and
 *          PMU/RTC register blocks when their base addresses are zero.
 * @param dram Pointer to the DRAM instance whose fields are defaulted.
 */
static void sun300iw1_dram_set_defaults(sunxi_dram_t *dram)
{
	if (dram->memory_base == 0U)
		dram->memory_base = (uintptr_t)0x80000000U;
	if (dram->memory_size == 0U)
		dram->memory_size = (size_t)0x80000000U;

	if (dram->registers.ccu.base == 0U)
		dram->registers.ccu = (sunxi_dram_register_t){
			.base = SUNXI_CCU_APP_BASE,
			.size = 0x1000U,
		};
	if (dram->registers.aon_ccu.base == 0U)
		dram->registers.aon_ccu = (sunxi_dram_register_t){
			.base = SUNXI_CCU_AON_BASE,
			.size = 0x1000U,
		};
	if (dram->registers.mctl_com.base == 0U)
		dram->registers.mctl_com = (sunxi_dram_register_t){
			.base = SUNXI_MCTL_COM_BASE,
			.size = 0x1000U,
		};
	if (dram->registers.mctl_phy.base == 0U)
		dram->registers.mctl_phy = (sunxi_dram_register_t){
			.base = SUNXI_MCTL_PHY_BASE,
			.size = 0x1000U,
		};
	if (dram->registers.sysctrl.base == 0U)
		dram->registers.sysctrl = (sunxi_dram_register_t){
			.base = SUNXI_SYSCTRL_BASE,
			.size = 0x1000U,
		};
	if (dram->registers.r_prcm.base == 0U)
		dram->registers.r_prcm = (sunxi_dram_register_t){
			.base = SUNXI_PRCM_BASE,
			.size = 0x400U,
		};
	if (dram->registers.pmu_rtc.base == 0U)
		dram->registers.pmu_rtc = (sunxi_dram_register_t){
			.base = SUNXI_PMU_RTC_BASE,
			.size = 0x400U,
		};
}

/**
 * @brief Convert nanoseconds to clock cycles for DRAM timing.
 *
 * This function calculates the corresponding number of clock cycles for a given 
 * duration in nanoseconds, based on the DRAM controller clock frequency.
 *
 * @param para Pointer to a struct containing DRAM parameters, including the clock frequency.
 * @param nanoseconds The time duration in nanoseconds to be converted.
 * 
 * @return The equivalent time in clock cycles (rounded up) for the given duration.
 */
static int ns_to_t(dram_para_t *para, int nanoseconds)
{
	const unsigned int ctrl_freq = para->dram_clk / 2;

	// Return the time in clock cycles, rounded up
	return DIV_ROUND_UP(ctrl_freq * nanoseconds, 1000);
}

/** @brief ns_to_t() with a lower bound. */
static uint32_t ns_to_t_min(dram_para_t *para, int nanoseconds, uint32_t min_cycles)
{
	return max((uint32_t)ns_to_t(para, nanoseconds), min_cycles);
}

/**
 * @brief Report whether the SoC is resuming from standby.
 *
 * DRAM content is being held in self refresh in that case, so it must neither
 * be re-initialized from scratch nor overwritten by a memory test.
 */
static bool dram_is_standby_resume(const sunxi_dram_t *dram)
{
	return (readl(dram->registers.r_prcm.base + 0x1c0U) & 0xfU) == 1U;
}

/**
 * @brief Enable all DRAM masters.
 *
 * This function enables all masters in the DRAM controller by writing to the 
 * appropriate registers. It also introduces a small delay to ensure the changes 
 * are applied.
 */
static void dram_enable_all_master(const sunxi_dram_t *dram)
{
	writel(~0, (dram->registers.mctl_com.base + MCTL_COM_MAER0)); // Enable all masters in MAER0
	writel(0xff, (dram->registers.mctl_com.base + MCTL_COM_MAER1)); // Enable all masters in MAER1
	writel(0xffff, (dram->registers.mctl_com.base + MCTL_COM_MAER2)); // Enable all masters in MAER2
	udelay(10); // Delay for 10 microseconds to allow changes to take effect
}

/**
 * @brief Disable all DRAM masters.
 *
 * This function disables all masters in the DRAM controller by writing to the 
 * appropriate registers. It also introduces a small delay to ensure the changes 
 * are applied.
 */
static void dram_disable_all_master(const sunxi_dram_t *dram)
{
	writel(1, (dram->registers.mctl_com.base + MCTL_COM_MAER0)); // Disable all masters in MAER0
	writel(0, (dram->registers.mctl_com.base + MCTL_COM_MAER1)); // Disable all masters in MAER1
	writel(0, (dram->registers.mctl_com.base + MCTL_COM_MAER2)); // Disable all masters in MAER2
	udelay(10); // Delay for 10 microseconds to allow changes to take effect
}

/**
 * @brief Perform eye delay compensation for DRAM timings.
 *
 * This function configures various delay parameters for DRAM by manipulating 
 * specific PHY (Physical Layer) control registers. The compensation ensures 
 * that the timing of various signal transitions (e.g., DQS, RAS, CAS) is optimized 
 * for the DRAM device, based on the provided timing parameters.
 * The adjustments are based on values extracted from the `dram_para_t` structure.
 * The function configures the appropriate delay settings for data signals, command 
 * signals, and other necessary PHY control registers.
 *
 * @param para Pointer to a structure containing the DRAM timing parameters. These 
 *             parameters are used to configure delays for various signal lines 
 *             in the DRAM controller.
 */
static void eye_delay_compensation(const sunxi_dram_t *dram, dram_para_t *para) // s1
{
	uint32_t delay, i = 0;

	// DATn0IOCR, n =  0...7 - Configure delay for DATn0 I/O control registers
	delay = (para->dram_tpr11 & 0xf) << 9; // Extract and adjust delay from dram_tpr11
	delay |= (para->dram_tpr12 & 0xf) << 1; // Extract and adjust delay from dram_tpr12
	for (i = 0; i < 9; i++)
		setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DATX0IOCR(i)), delay);

	// DATn1IOCR, n =  0...7 - Configure delay for DATn1 I/O control registers
	delay = (para->dram_tpr11 & 0xf0) << 5; // Extract and adjust delay from dram_tpr11
	delay |= (para->dram_tpr12 & 0xf0) >> 3; // Extract and adjust delay from dram_tpr12
	for (i = 0; i < 9; i++)
		setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DATX1IOCR(i)), delay);

	// PGCR0: Assert AC loopback FIFO reset
	clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR0), 0x04000000);

	// DQS0 read and write delay configuration
	delay = (para->dram_tpr11 & 0xf0000) >> 7; // Extract delay from dram_tpr11
	delay |= (para->dram_tpr12 & 0xf0000) >> 15; // Extract delay from dram_tpr12
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DATX0IOCR(9)), delay); // Configure DQS0 positive delay
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DATX0IOCR(10)), delay); // Configure DQS0 negative delay

	// DQS1 read and write delay configuration
	delay = (para->dram_tpr11 & 0xf00000) >> 11; // Extract delay from dram_tpr11
	delay |= (para->dram_tpr12 & 0xf00000) >> 19; // Extract delay from dram_tpr12
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DATX1IOCR(9)), delay); // Configure DQS1 positive delay
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DATX1IOCR(10)), delay); // Configure DQS1 negative delay

	// DQS0 enable bit delay configuration
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DXnSDLR6(0)), (para->dram_tpr11 & 0xf0000) << 9);

	// DQS1 enable bit delay configuration
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DXnSDLR6(1)), (para->dram_tpr11 & 0xf00000) << 5);

	// PGCR0: Release AC loopback FIFO reset
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR0), (1 << 26));

	// Wait for 1 microsecond to ensure changes take effect
	udelay(1);

	// Set RAS, CAS, and CA delay for DRAM timing
	delay = (para->dram_tpr10 & 0xf0) << 4; // Extract delay from dram_tpr10
	for (i = 6; i < 27; ++i) {
		setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_ACIOCR1(i)),
			delay); // Apply delay to AC IO control registers
	}

	// Set CK CS delay based on dram_tpr10
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_ACIOCR1(2)), (para->dram_tpr10 & 0x0f) << 8);
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_ACIOCR1(3)), para->dram_tpr10 & 0xf00);
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_ACIOCR1(28)), (para->dram_tpr10 >> 4) & 0xf00);
}

/** @brief Controller timing values, in controller clock cycles. */
typedef struct {
	uint32_t tccd, tfaw, trrd, trcd, trc;
	uint32_t txp, twtr, trtp, twr, trp, tras;
	uint32_t trfc, trefi;
} sun300iw1_dram_timing_t;

/** @brief Take the timings from dram_tpr0..2, used when dram_tpr13 bit 1 is set. */
static void mctl_load_timing(const dram_para_t *para, sun300iw1_dram_timing_t *t)
{
	const uint32_t tpr0 = para->dram_tpr0, tpr1 = para->dram_tpr1, tpr2 = para->dram_tpr2;

	t->tccd = (tpr0 >> 21) & 0x7;
	t->tfaw = (tpr0 >> 15) & 0x3f;
	t->trrd = (tpr0 >> 11) & 0xf;
	t->trcd = (tpr0 >> 6) & 0x1f;
	t->trc = tpr0 & 0x3f;

	t->txp = (tpr1 >> 23) & 0x1f;
	t->twtr = (tpr1 >> 20) & 0x7;
	t->trtp = (tpr1 >> 15) & 0x1f;
	t->twr = (tpr1 >> 11) & 0xf;
	t->trp = (tpr1 >> 6) & 0x1f;
	t->tras = tpr1 & 0x3f;

	t->trfc = (tpr2 >> 12) & 0x1ff;
	t->trefi = tpr2 & 0xfff;
}

/**
 * @brief Compute the timings from the DRAM type and clock.
 *
 * The result is also stored back to dram_tpr0..2.
 */
static void mctl_auto_timing(dram_para_t *para, sun300iw1_dram_timing_t *t)
{
	const uint32_t type = para->dram_type;
	const uint32_t refresh_mode = (para->dram_tpr4 >> 12) & 0xf;

	t->tccd = 2;

	switch (type) {
	case SUNXI_DRAM_TYPE_DDR2:
		t->tfaw = ns_to_t(para, 50);
		t->trrd = ns_to_t(para, 10);
		t->trcd = ns_to_t(para, 20);
		t->trc = ns_to_t(para, 65);
		t->txp = 2;
		t->twtr = ns_to_t(para, 8);
		t->trp = ns_to_t(para, 15);
		t->twr = t->trp;
		t->tras = ns_to_t(para, 45);
		t->trfc = ns_to_t(para, 328);
		t->trefi = DIV_ROUND_UP(ns_to_t(para, 7800), 32);
		break;
	case SUNXI_DRAM_TYPE_DDR3:
		t->twtr = ns_to_t_min(para, 8, 2);
		t->twr = ns_to_t_min(para, 15, 2);
		if (para->dram_clk <= 800) {
			t->tfaw = ns_to_t(para, 50);
			t->trrd = ns_to_t_min(para, 10, 2);
			t->trcd = ns_to_t(para, 15);
			t->trp = t->trcd;
			t->trc = ns_to_t(para, 53);
			t->tras = ns_to_t(para, 38);
			t->txp = t->twtr;
		} else {
			t->tfaw = ns_to_t(para, 35);
			t->trrd = ns_to_t_min(para, 6, 2);
			t->trcd = ns_to_t(para, 14);
			t->trp = t->trcd;
			t->trc = ns_to_t(para, 48);
			t->tras = ns_to_t(para, 34);
			t->txp = t->trrd;
		}
		t->trfc = ns_to_t(para, 350);
		t->trefi = DIV_ROUND_UP(ns_to_t(para, 7800), 32);
		break;
	case SUNXI_DRAM_TYPE_LPDDR2:
	case SUNXI_DRAM_TYPE_LPDDR3:
		t->tfaw = ns_to_t_min(para, 50, 4);
		t->trrd = ns_to_t_min(para, 10, 1);
		t->trcd = ns_to_t_min(para, 24, 2);
		t->trc = ns_to_t(para, 70);
		t->twtr = ns_to_t_min(para, 8, 2);
		t->txp = (type == SUNXI_DRAM_TYPE_LPDDR2) ? ns_to_t_min(para, 8, 1) : t->twtr;
		t->twr = ns_to_t_min(para, 15, 2);
		t->trp = ns_to_t(para, 17);
		t->tras = ns_to_t(para, 42);
		t->trfc = ns_to_t(para, 210);
		t->trefi = DIV_ROUND_UP(ns_to_t(para, 3900), 32);
		break;
	default:
		t->tfaw = 16;
		t->trrd = 3;
		t->trcd = 6;
		t->trc = 20;
		t->txp = 10;
		t->twtr = 3;
		t->twr = 8;
		t->trp = 6;
		t->tras = 14;
		t->trfc = 128;
		t->trefi = 98;
		break;
	}
	t->trtp = t->twtr;

	/* dram_tpr4[15:12] asks for more frequent refresh: 1 = 3.9us, 2 = 1.95us */
	if (refresh_mode == 1 || refresh_mode == 2) {
		const bool ddr = (type == SUNXI_DRAM_TYPE_DDR2) || (type == SUNXI_DRAM_TYPE_DDR3);

		t->trefi /= (refresh_mode == 1) ? (ddr ? 2 : 1) : (ddr ? 4 : 2);
	}

	para->dram_tpr0 = (t->tccd << 21) | (t->tfaw << 15) | (t->trrd << 11) | (t->trcd << 6) | t->trc;
	para->dram_tpr1 = (t->txp << 23) | (t->twtr << 20) | (t->trtp << 15) | (t->twr << 11) | (t->trp << 6) | t->tras;
	para->dram_tpr2 = (t->trfc << 12) | t->trefi;
}

/** @brief A mode register from the parameters wins when its upper half is set. */
static void mctl_default_mr(uint32_t *mr, uint32_t value)
{
	if ((*mr >> 16) == 0U)
		*mr = value;
}

/**
 * @brief Set the DRAM timing parameters for the specified DRAM type.
 *
 * Timings are computed from the DRAM type and clock, or taken from dram_tpr0..2
 * when dram_tpr13 bit 1 is set, and written together with the mode registers
 * and the initialization delays. The values follow the vendor V1.05 driver.
 *
 * @param dram Pointer to the DRAM instance.
 * @param para Pointer to the DRAM parameters; dram_mr0..3 and dram_tpr0..2 are
 *             updated with the values in use.
 */
static void mctl_set_timing_params(const sunxi_dram_t *dram, dram_para_t *para)
{
	const uint32_t clk = para->dram_clk;
	sun300iw1_dram_timing_t t;

	uint32_t tcksrx, tckesr, trd2wr, twr2rd, trasmax, twtp, tcke, tmod, tmrd, tmrw;
	uint32_t tcl, tcwl, t_rdata_en, wr_latency;
	uint32_t mr0 = 0, mr1 = 0, mr2 = 0, mr3 = 0;
	uint32_t tdinit0, tdinit1, tdinit2, tdinit3;

	if (para->dram_tpr13 & (1 << 1))
		mctl_load_timing(para, &t);
	else
		mctl_auto_timing(para, &t);

	switch (para->dram_type) {
	case SUNXI_DRAM_TYPE_DDR2:
		if (clk <= 409) {
			t_rdata_en = 1;
			tcl = 3;
			mr0 = 0x0a63;
		} else {
			t_rdata_en = 2;
			tcl = 4;
			mr0 = 0x0e73;
		}
		mr1 = para->dram_mr1;
		tcwl = 3;
		wr_latency = 1;
		trasmax = clk / 30;
		twtp = t.twr + 5;
		twr2rd = t.twtr + 5;
		trd2wr = 4;
		tcksrx = 5;
		tckesr = 4;
		tcke = 3;
		tmod = 12;
		tmrd = 2;
		tmrw = 0;

		tdinit0 = 400 * clk + 1;
		tdinit1 = 500 * clk / 1000 + 1;
		tdinit2 = 200 * clk + 1;
		tdinit3 = 1 * clk + 1;
		break;
	case SUNXI_DRAM_TYPE_DDR3:
		if (clk <= 800) {
			mr0 = 0x1c70;
			mr2 = 0x18;
			tcl = 6;
			wr_latency = 2;
			tcwl = 4;
			t_rdata_en = 4;
		} else {
			mr0 = 0x1e14;
			mr2 = 0x20;
			tcl = 7;
			wr_latency = 3;
			tcwl = 5;
			t_rdata_en = 5;
		}
		mr1 = para->dram_mr1;
		trasmax = clk / 30;
		twtp = tcwl + 2 + t.twr; // WL+BL/2+tWR
		twr2rd = tcwl + 2 + t.twtr; // WL+BL/2+tWTR
		trd2wr = (((para->dram_tpr13 & 0xc) != 0x04) && clk > 912) ? 6 : 5;
		tcksrx = 5;
		tckesr = 4;
		tcke = 3;
		tmod = 12;
		tmrd = 4;
		tmrw = 0;

		tdinit0 = 500 * clk + 1; // 500 us
		tdinit1 = 360 * clk / 1000 + 1; // 360 ns
		tdinit2 = 200 * clk + 1; // 200 us
		tdinit3 = 1 * clk + 1; //   1 us
		break;
	case SUNXI_DRAM_TYPE_LPDDR2:
		mr1 = 195;
		mr2 = 6;
		mr3 = para->dram_mr3;
		tcl = 4;
		tcwl = 2;
		wr_latency = 1;
		t_rdata_en = 3;
		trasmax = clk / 60;
		twtp = t.twr + 5;
		twr2rd = t.twtr + 5;
		trd2wr = 10;
		tcksrx = 5;
		tckesr = 5;
		tcke = 2;
		tmod = 5;
		tmrd = 5;
		tmrw = 3;

		tdinit0 = 200 * clk + 1;
		tdinit1 = 100 * clk / 1000 + 1;
		tdinit2 = 11 * clk + 1;
		tdinit3 = 1 * clk + 1;
		break;
	case SUNXI_DRAM_TYPE_LPDDR3:
		if (clk <= 800) {
			tcwl = 3;
			tcl = 6;
			wr_latency = 2;
			t_rdata_en = 5;
			mr2 = 10;
		} else {
			tcwl = 4;
			tcl = 7;
			wr_latency = 3;
			t_rdata_en = 6;
			mr2 = 12;
		}
		mr1 = 195;
		mr3 = para->dram_mr3;
		trasmax = clk / 60;
		twtp = tcwl + 5 + t.twr;
		twr2rd = tcwl + 5 + t.twtr;
		trd2wr = 13;
		tcksrx = 5;
		tckesr = 5;
		tcke = 3;
		tmod = 12;
		tmrd = 5;
		tmrw = 5;

		tdinit0 = 200 * clk + 1;
		tdinit1 = 100 * clk / 1000 + 1;
		tdinit2 = 11 * clk + 1;
		tdinit3 = 1 * clk + 1;
		break;
	default:
		twr2rd = 8;
		tcksrx = 4;
		tckesr = 3;
		trd2wr = 4;
		trasmax = 27;
		twtp = 12;
		tcke = 2;
		tmod = 6;
		tmrd = 2;
		tmrw = 0;
		tcwl = 3;
		tcl = 3;
		wr_latency = 1;
		t_rdata_en = 1;
		tdinit3 = 0;
		tdinit2 = 0;
		tdinit1 = 0;
		tdinit0 = 0;
		break;
	}

	/* tRTP + tRP must cover CL + 2 */
	if (t.trtp + t.trp < tcl + 2)
		t.trtp = tcl + 2 - t.trp;

	/* Set mode registers */
	mctl_default_mr(&para->dram_mr0, mr0);
	mctl_default_mr(&para->dram_mr1, mr1);
	mctl_default_mr(&para->dram_mr2, mr2);
	mctl_default_mr(&para->dram_mr3, mr3);
	writel(para->dram_mr0 & 0xffff, (dram->registers.mctl_phy.base + MCTL_PHY_DRAM_MR0));
	writel(para->dram_mr1 & 0xffff, (dram->registers.mctl_phy.base + MCTL_PHY_DRAM_MR1));
	writel(para->dram_mr2 & 0xffff, (dram->registers.mctl_phy.base + MCTL_PHY_DRAM_MR2));
	writel(para->dram_mr3 & 0xffff, (dram->registers.mctl_phy.base + MCTL_PHY_DRAM_MR3));
	writel((para->dram_odt_en >> 4) & 0x3, (dram->registers.mctl_phy.base + MCTL_PHY_LP3MR11));

	/* Set dram timing DRAMTMG0 - DRAMTMG5 */
	writel((twtp << 24) | (t.tfaw << 16) | (trasmax << 8) | (t.tras << 0),
		(dram->registers.mctl_phy.base + MCTL_PHY_DRAMTMG0));
	writel((t.txp << 16) | (t.trtp << 8) | (t.trc << 0), (dram->registers.mctl_phy.base + MCTL_PHY_DRAMTMG1));
	writel((tcwl << 24) | (tcl << 16) | (trd2wr << 8) | (twr2rd << 0),
		(dram->registers.mctl_phy.base + MCTL_PHY_DRAMTMG2));
	writel((tmrw << 16) | (tmrd << 12) | (tmod << 0), (dram->registers.mctl_phy.base + MCTL_PHY_DRAMTMG3));
	writel((t.trcd << 24) | (t.tccd << 16) | (t.trrd << 8) | (t.trp << 0),
		(dram->registers.mctl_phy.base + MCTL_PHY_DRAMTMG4));
	writel((tcksrx << 24) | (tcksrx << 16) | (tckesr << 8) | (tcke << 0),
		(dram->registers.mctl_phy.base + MCTL_PHY_DRAMTMG5));

	/* Set dual rank timing */
	clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DRAMTMG8), 0xf000ffff,
		(clk <= 800) ? 0xf0006610 : 0xf0007610);

	/* Set phy interface time PITMG0, PTR3, PTR4 */
	writel((0x2 << 24) | (t_rdata_en << 16) | (1 << 8) | (wr_latency << 0),
		(dram->registers.mctl_phy.base + MCTL_PHY_PITMG0));
	writel(((tdinit0 << 0) | (tdinit1 << 20)), (dram->registers.mctl_phy.base + MCTL_PHY_PTR3));
	writel(((tdinit2 << 0) | (tdinit3 << 20)), (dram->registers.mctl_phy.base + MCTL_PHY_PTR4));

	/* Set refresh timing and mode */
	writel((t.trefi << 16) | (t.trfc << 0), (dram->registers.mctl_phy.base + MCTL_PHY_RFSHTMG));
	writel((t.trefi << 15) & 0x0fff0000, (dram->registers.mctl_phy.base + MCTL_PHY_RFSHCTL1));
}

/**
 * @brief Set the DDR PLL clock based on the given DRAM parameters.
 * 
 * This function configures the PLL clock for the DDR memory controller based on 
 * the DRAM parameters passed in the `dram_para_t` structure. It calculates the
 * PLL parameters (such as the PLL multiplier and divider) and writes them to the
 * appropriate registers to enable the PLL and ensure it locks to the desired frequency.
 * It also configures the DRAM clock source to use the PLL.
 * 
 * The PLL is configured using the following parameters:
 * - PLL N (PLL multiplier) 
 * - PLL M0, M1 (input/output dividers)
 * - PLL enable and lock control
 * - Gate control for the PLL output
 * 
 * The function uses hardware registers to configure the PLL and waits for the PLL
 * to lock before enabling the output gate and selecting the PLL as the clock source
 * for the DRAM controller.
 * 
 * @param index The index used to determine which PLL clock configuration to use.
 *              This is typically used to select different PLL configurations 
 *              based on the input parameters.
 * @param para A pointer to a structure containing the DRAM parameters, including:
 *             - dram_clk: The DRAM clock frequency in MHz.
 *             - dram_tpr13: Contains information for selecting PLL configurations.
 *             - dram_tpr9: Used for PLL clock calculation.
 *             - dram_tpr10: Contains high-speed oscillator frequency for PLL calculation.
 * 
 * @return The resulting DDR PLL frequency in Hz, calculated as:
 *         \[
 *         \text{hosc\_freq} \times n / p0 / m0 / m1
 *         \]
 *         Where:
 *         - \(\text{hosc\_freq}\) is the high-speed oscillator frequency.
 *         - \(n\) is the PLL multiplier.
 *         - \(p0, m0, m1\) are divider values for the PLL.
 * 
 * @note The PLL frequency calculation takes into account the DRAM clock, dividers,
 *       and the high-speed oscillator frequency (`hosc_freq`). 
 *       The function assumes that `dram_tpr13`, `dram_tpr9`, and `dram_tpr10`
 *       contain the necessary information for PLL configuration.
 * 
 * @note This function performs low-level hardware register writes to configure the PLL
 *       and DRAM clock. It directly interacts with the hardware, so it's intended for
 *       use in a low-level driver or platform-specific initialization code.
 * 
 * @note The function waits for the PLL to lock, which involves polling a lock status
 *       bit in the PLL control register. It then enables the output gate to allow the
 *       PLL to drive the DRAM clock.
 * 
 * @note Ensure that the values in the `dram_para_t` structure are valid and appropriate
 *       for your system configuration before calling this function.
 */
static int ccu_set_pll_ddr_clk(const sunxi_dram_t *dram, int index, dram_para_t *para)
{
	uint32_t reg_val = 0, n = 12, m1 = 1, p0 = 1, m0 = 1, pll_clk, hosc_freq;

	if (((para->dram_tpr13 >> 6) & 0x1) == index)
		pll_clk = (para->dram_clk << 1);
	else
		pll_clk = (para->dram_tpr9 << 1);

	hosc_freq = (para->dram_tpr10 >> 16) & 0xff;
	pr_debug("set hosc_freq = 0x%x\n", hosc_freq);
	n = pll_clk * m0 * m1 / hosc_freq;
	if (n < 12) {
		n = n * 4;
		m1 = 2;
		m0 = 2;
	}

	clrsetbits_le32(dram->registers.aon_ccu.base + PLL_DDR_CTRL_REG,
		PLL_DDR_CTRL_REG_PLL_N_CLEAR_MASK | PLL_DDR_CTRL_REG_PLL_OUTPUT_DIV2_CLEAR_MASK |
			PLL_DDR_CTRL_REG_PLL_INPUT_DIV_CLEAR_MASK | PLL_DDR_CTRL_REG_PLL_OUTPUT_GATE_CLEAR_MASK,
		(PLL_DDR_CTRL_REG_PLL_EN_ENABLE << PLL_DDR_CTRL_REG_PLL_EN_OFFSET) |
			(PLL_DDR_CTRL_REG_PLL_LDO_EN_ENABLE << PLL_DDR_CTRL_REG_PLL_LDO_EN_OFFSET) |
			((n - 1) << PLL_DDR_CTRL_REG_PLL_N_OFFSET) |
			((m1 - 1) << PLL_DDR_CTRL_REG_PLL_INPUT_DIV_OFFSET) |
			((m0 - 1) << PLL_DDR_CTRL_REG_PLL_OUTPUT_DIV2_OFFSET));

	/* Clear PLL Lock */
	reg_val = readl(dram->registers.aon_ccu.base + PLL_DDR_CTRL_REG);
	reg_val &= ~PLL_DDR_CTRL_REG_LOCK_ENABLE_CLEAR_MASK;
	writel(reg_val, dram->registers.aon_ccu.base + PLL_DDR_CTRL_REG);

	/* Set PLL Lock */
	reg_val = readl(dram->registers.aon_ccu.base + PLL_DDR_CTRL_REG);
	writel(reg_val | (PLL_DDR_CTRL_REG_LOCK_ENABLE_ENABLE << PLL_DDR_CTRL_REG_LOCK_ENABLE_OFFSET),
		dram->registers.aon_ccu.base + PLL_DDR_CTRL_REG);

	/* Wait PLL Lock */
	while (!(readl(dram->registers.aon_ccu.base + PLL_DDR_CTRL_REG) &
		 PLL_DDR_CTRL_REG_LOCK_LOCKED__IT_INDICATES_THAT_THE_PLL_HAS_BEEN_STABLE
			 << PLL_DDR_CTRL_REG_LOCK_OFFSET))
		;
	udelay(20);

	/* Set Gate Open */
	reg_val = readl(dram->registers.aon_ccu.base + PLL_DDR_CTRL_REG);
	reg_val |= (PLL_DDR_CTRL_REG_PLL_OUTPUT_GATE_ENABLE << PLL_DDR_CTRL_REG_PLL_OUTPUT_GATE_OFFSET);
	writel(reg_val, dram->registers.aon_ccu.base + PLL_DDR_CTRL_REG);

	reg_val = readl((dram->registers.ccu.base + DRAM_CLK_REG));
	reg_val &= ~DRAM_CLK_REG_DRAM_CLK_SEL_CLEAR_MASK;
	reg_val &= ~(DRAM_CLK_REG_DRAM_DIV1_CLEAR_MASK | DRAM_CLK_REG_DRAM_DIV2_CLEAR_MASK);
	reg_val |= ((DRAM_CLK_REG_DRAM_CLK_GATING_CLOCK_IS_ON << DRAM_CLK_REG_DRAM_CLK_GATING_OFFSET) |
		    (DRAM_CLK_REG_DRAM_CLK_SEL_DDRPLL << DRAM_CLK_REG_DRAM_CLK_SEL_OFFSET));
	writel(reg_val, (dram->registers.ccu.base + DRAM_CLK_REG));

	return ((hosc_freq * n) / p0 / m0 / m1);
}

/**
 * @brief Measure the oscillator with the CCU frequency counter.
 *
 * The PLL factors must match the crystal that is really fitted, so do not rely
 * on what the rest of the image assumes: a 40 MHz board treated as a 24 MHz one
 * would run the DRAM at 1.67 times the requested clock.
 */
static uint32_t mctl_detect_hosc_mhz(const sunxi_dram_t *dram)
{
	const uintptr_t reg = dram->registers.aon_ccu.base + HOSC_FREQ_DET;
	uint32_t count;

	clrbits_le32(reg, HOSC_FREQ_DET_HOSC_CLEAR_MASK);
	setbits_le32(reg, HOSC_FREQ_DET_HOSC_ENABLE_DETECT);
	while ((readl(reg) & HOSC_FREQ_DET_HOSC_FREQ_READY_CLEAR_MASK) == 0U) {
	}
	count = (readl(reg) & HOSC_FREQ_DET_HOSC_FREQ_DET_CLEAR_MASK) >> HOSC_FREQ_DET_HOSC_FREQ_DET_OFFSET;

	return (count < (HOSC_24M_COUNTER + HOSC_40M_COUNTER) / 2) ? HOSC_FREQ_24M : HOSC_FREQ_40M;
}

/**
 * @brief Initializes the MCTL (Memory Controller) system by configuring the DRAM and MBUS clocks and resets.
 * 
 * This function initializes the Memory Controller by performing a sequence of hardware register writes 
 * to assert and deassert resets, configure clock gating, and enable the necessary clock sources for DRAM
 * operation. It configures the DRAM clock PLL and updates the clock settings based on the system's 
 * oscillator frequency (HOSC). Additionally, it enables the MCTL clock and prepares the system for 
 * further memory operations.
 * 
 * The steps performed by this function include:
 * 1. Asserting and deasserting the MBUS and DRAM resets.
 * 2. Configuring the MBUS and DRAM clock gating.
 * 3. Setting the DRAM clock PLL frequency and enabling the clock for DRAM operations.
 * 4. Enabling the MCTL clock for PHY access.
 * 
 * This function directly manipulates hardware registers for clock configuration, reset control, and 
 * memory initialization. It's intended for low-level hardware initialization and should be executed 
 * early in the system's startup sequence.
 * 
 * @param para A pointer to a structure of type `dram_para_t` which contains the DRAM configuration 
 *             parameters, including the DRAM clock frequency and PLL settings.
 * 
 * @note This function assumes that the hardware addresses for the clock and reset control registers 
 *       are correct and the system is ready for memory controller configuration.
 * 
 * @note The function uses `udelay` to introduce delays, which might not be precise on all platforms. 
 *       Ensure that the delays are sufficient for your platform's clock configuration to take effect.
 * 
 * @note The measured HOSC frequency is stored in `dram_tpr10` bits 16-23 of `para`.
 * 
 * @note The `ccu_set_pll_ddr_clk` function is called to configure the PLL for DRAM based on the 
 *       passed parameters. It returns the actual DRAM frequency, which is stored in `para->dram_clk`.
 * 
 * @note This function performs critical operations on the system's memory and clocking hardware and 
 *       should be executed with care, particularly when the system is in the early stages of booting.
 */
static void mctl_sys_init(const sunxi_dram_t *dram, dram_para_t *para)
{
	uint32_t reg_val = 0;

	/* Assert MBUS reset */
	reg_val = readl(dram->registers.ccu.base + BUS_Reset1_REG);
	reg_val &= ~BUS_Reset1_REG_MBUS_RSTN_SW_CLEAR_MASK;
	writel(reg_val, (dram->registers.ccu.base + BUS_Reset1_REG));

	/* Close MBUS gate */
	reg_val = readl((dram->registers.ccu.base + BUS_CLK_GATING1_REG));
	reg_val &= ~BUS_CLK_GATING1_REG_MBUS_GATE_SW_CLEAR_MASK;
	writel(reg_val, (dram->registers.ccu.base + BUS_CLK_GATING1_REG));

	/* Assert DRAM reset */
	reg_val = readl(dram->registers.ccu.base + BUS_Reset0_REG);
	reg_val &= ~BUS_Reset0_REG_DRAM_CLEAR_MASK;
	writel(reg_val, (dram->registers.ccu.base + BUS_Reset0_REG));

	/* Close DRAM gate */
	reg_val = readl((dram->registers.ccu.base + BUS_CLK_GATING0_REG));
	reg_val &= ~BUS_CLK_GATING0_REG_DRAM_GATING_CLEAR_MASK;
	writel(reg_val, (dram->registers.ccu.base + BUS_CLK_GATING0_REG));

	/* Close DRAM clock gating */
	reg_val = readl(dram->registers.ccu.base + DRAM_CLK_REG);
	reg_val &= ~DRAM_CLK_REG_DRAM_CLK_GATING_CLEAR_MASK;
	writel(reg_val, (dram->registers.ccu.base + DRAM_CLK_REG));

	/* Update DRAM clock configuration */
	reg_val = readl(dram->registers.ccu.base + DRAM_CLK_REG);
	reg_val |= (DRAM_CLK_REG_DRAM_UPD_VALID << DRAM_CLK_REG_DRAM_UPD_OFFSET);
	writel(reg_val, (dram->registers.ccu.base + DRAM_CLK_REG));
	udelay(10);

	/* The PLL factors depend on the oscillator, tell ccu_set_pll_ddr_clk() in dram_tpr10[23:16] */
	para->dram_tpr10 &= ~(0xffU << 16);
	para->dram_tpr10 |= mctl_detect_hosc_mhz(dram) << 16;

	/* Set PLL for DDR clock */
	reg_val = ccu_set_pll_ddr_clk(dram, 0, para);
	pr_debug("FREQ = %dMHz\n", reg_val);
	para->dram_clk = reg_val / 2; // Store the actual DRAM clock frequency
	udelay(100);

	/* Disable all DRAM masters (if any) */
	dram_disable_all_master(dram);

	/* Deassert DRAM reset */
	reg_val = readl((dram->registers.ccu.base + BUS_Reset0_REG));
	reg_val |= (BUS_Reset0_REG_DRAM_DE_ASSERT << BUS_Reset0_REG_DRAM_OFFSET);
	writel(reg_val, (dram->registers.ccu.base + BUS_Reset0_REG));

	/* Deassert MBUS reset */
	reg_val = readl((dram->registers.ccu.base + BUS_Reset1_REG));
	reg_val |= (BUS_Reset1_REG_MBUS_RSTN_SW_DE_ASSERT << BUS_Reset1_REG_MBUS_RSTN_SW_OFFSET);
	writel(reg_val, (dram->registers.ccu.base + BUS_Reset1_REG));

	/* Open DRAM clock gating */
	reg_val = readl((dram->registers.ccu.base + BUS_CLK_GATING0_REG));
	reg_val |= (BUS_CLK_GATING0_REG_DRAM_GATING_CLOCK_IS_ON << BUS_CLK_GATING0_REG_DRAM_GATING_OFFSET);
	writel(reg_val, (dram->registers.ccu.base + BUS_CLK_GATING0_REG));

	/* Open MBUS clock gate */
	reg_val = readl((dram->registers.ccu.base + BUS_CLK_GATING1_REG));
	reg_val |= (BUS_CLK_GATING1_REG_MBUS_GATE_SW_CLOCK_IS_ON << BUS_CLK_GATING1_REG_MBUS_GATE_SW_OFFSET);
	writel(reg_val, (dram->registers.ccu.base + BUS_CLK_GATING1_REG));

	/* Open DRAM controller clock gating */
	reg_val = readl(dram->registers.ccu.base + DRAM_CLK_REG);
	reg_val |= (DRAM_CLK_REG_DRAM_CLK_GATING_CLOCK_IS_ON << DRAM_CLK_REG_DRAM_CLK_GATING_OFFSET);
	writel(reg_val, dram->registers.ccu.base + DRAM_CLK_REG);

	/* Update DRAM clock again after enabling */
	reg_val = readl(dram->registers.ccu.base + DRAM_CLK_REG);
	reg_val |= (DRAM_CLK_REG_DRAM_UPD_VALID << DRAM_CLK_REG_DRAM_UPD_OFFSET);
	writel(reg_val, dram->registers.ccu.base + DRAM_CLK_REG);
	udelay(5);

	/* Enable MCTL (Memory Controller) clock */
	writel(0x8000, (dram->registers.mctl_phy.base + MCTL_PHY_CLKEN));
	udelay(10);
}

/**
 * @brief Initializes the memory controller with the specified parameters.
 * 
 * This function configures the memory controller by setting various parameters such as SDRAM type, 
 * word width, rank, bank, row, and address mapping. It also configures additional settings like the 
 * controller wait time, ODTMAP, and specific register values for different DRAM configurations.
 *
 * @param para Pointer to a structure containing the DRAM parameters. The structure should contain
 *             values such as DRAM type, size, ranks, timing parameters, and other relevant settings.
 * 
 * @note This function assumes that the base addresses for the memory controller (dram->registers.mctl_com.base,
 *       dram->registers.mctl_phy.base) and the relevant register offsets are correctly defined elsewhere in the code.
 *       The specific register settings depend on the DRAM type and configuration (e.g., LPDDR2, LPDDR3).
 *
 */
static void mctl_com_init(const sunxi_dram_t *dram, dram_para_t *para)
{
	uint32_t val, width;
	unsigned long ptr;
	int i;

	// Setting controller wait time
	clrsetbits_le32((dram->registers.mctl_com.base + MCTL_COM_DBGCR), 0x3f00, 0x2000);

	// Set SDRAM type and word width
	val = readl((dram->registers.mctl_com.base + MCTL_COM_WORK_MODE0)) & ~0x00fff000;
	val |= (para->dram_type & 0x7) << 16; ///< DRAM type
	val |= (~para->dram_para2 & 0x1) << 12; ///< DQ width
	val |= (1 << 22); ///< Additional configuration flag
	if (para->dram_type == SUNXI_DRAM_TYPE_LPDDR2 || para->dram_type == SUNXI_DRAM_TYPE_LPDDR3) {
		val |= (1 << 19); // Type 6 and 7 must use 1T
	} else {
		if (para->dram_tpr13 & (1 << 5))
			val |= (1 << 19);
	}
	writel(val, (dram->registers.mctl_com.base + MCTL_COM_WORK_MODE0));

	// Initialize rank, bank, row for single/dual or two different ranks
	if ((para->dram_para2 & (1 << 8)) && ((para->dram_para2 & 0xf000) != 0x1000))
		width = 32; // 32-bit width if dual-rank is configured
	else
		width = 16; // 16-bit width otherwise

	ptr = (dram->registers.mctl_com.base + MCTL_COM_WORK_MODE0);
	for (i = 0; i < width; i += 16) {
		val = readl(ptr) & 0xfffff000;

		val |= (para->dram_para2 >> 12) & 0x3; ///< Rank
		val |= ((para->dram_para1 >> (i + 12)) << 2) & 0x4; ///< Bank - 2
		val |= (((para->dram_para1 >> (i + 4)) - 1) << 4) & 0xff; ///< Row - 1

		// Convert from page size to column address width - 3
		switch ((para->dram_para1 >> i) & 0xf) {
		case 8:
			val |= 0xa00;
			break;
		case 4:
			val |= 0x900;
			break;
		case 2:
			val |= 0x800;
			break;
		case 1:
			val |= 0x700;
			break;
		default:
			val |= 0x600;
			break;
		}
		writel(val, ptr);
		ptr += 4;
	}

	// Set ODTMAP based on the number of ranks in use
	val = (readl((dram->registers.mctl_com.base + MCTL_COM_WORK_MODE0)) & 0x1) ? 0x303 : 0x201;
	writel(val, (dram->registers.mctl_phy.base + MCTL_PHY_ODTMAP));

	// Set mctl reg 3c4 to zero when using half DQ
	if (para->dram_para2 & (1 << 0))
		writel(0, (dram->registers.mctl_phy.base + MCTL_PHY_DXnGCR0(1)));

	// Set DRAM address mapping from dram_tpr4 parameter
	if (para->dram_tpr4) {
		setbits_le32((dram->registers.mctl_com.base + MCTL_COM_WORK_MODE0), (para->dram_tpr4 & 0x3) << 25);
		setbits_le32((dram->registers.mctl_com.base + MCTL_COM_WORK_MODE1), (para->dram_tpr4 & 0x7fc) << 10);
	}
}

/**
 * @brief Initializes the memory controller channel with the provided DRAM parameters.
 * 
 * This function configures the memory controller channel based on the provided DRAM parameters. 
 * It sets the DDR clock, adjusts PHY registers for DQS gating mode, enables/disable ODT (On-Die Termination),
 * configures PLL and SSCG, applies timing and voltage parameters, and performs necessary DRAM controller 
 * initialization and calibration steps. The function also handles power gating and waits for the status 
 * signals to complete.
 * 
 * @param ch_index The index of the memory channel to initialize (not used in this implementation).
 * @param para Pointer to a structure containing the DRAM configuration parameters. This structure includes:
 *             - dram_clk: DRAM clock frequency
 *             - dram_odt_en: ODT enable flag
 *             - dram_type: DRAM type (e.g., DDR3, LPDDR2, LPDDR3)
 *             - dram_tpr13: Timing parameter for DQS gating
 *             - dram_zq: ZQ calibration parameter
 *             - dram_para2: Additional parameters, including rank configuration
 *             - dram_tpr4: Additional timing parameter
 *             - dram_tpr13: Timing parameter for DQS gating mode
 * 
 * @return 1 if initialization was successful, 0 if there was a ZQ calibration error.
 * 
 * @note The function waits for several internal signals and completes multiple calibration steps. It assumes 
 *       the DRAM controller's base address (dram->registers.mctl_phy.base, dram->registers.mctl_com.base) and the relevant register offsets
 *       are correctly defined elsewhere in the system.
 * 
 * @warning This function relies on hardware-specific timing parameters and assumes correct memory controller 
 *          configuration for the target platform. Modifications to the registers or incorrect parameter values 
 *          may result in improper initialization or system instability.
 */
static unsigned int mctl_channel_init(const sunxi_dram_t *dram, unsigned int ch_index, dram_para_t *para)
{
	unsigned int val, dqs_gating_mode;

	dqs_gating_mode = (para->dram_tpr13 & 0xc) >> 2;

	// set DDR clock to half of CPU clock
	clrsetbits_le32((dram->registers.mctl_com.base + MCTL_COM_TMR), 0xfff, (para->dram_clk / 2) - 1);

	// MRCTRL0 nibble 3 undocumented
	clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR2), 0xf00, 0x300);

	if (para->dram_odt_en & 0x1)
		val = 0;
	else
		val = (1 << 5);

	// DX0GCR0, DX1GCR0
	for (int lane = 0; lane < 2; lane++) {
		if (para->dram_clk > 672)
			clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DXnGCR0(lane)), 0xf63e, val | 0x400);
		else
			clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DXnGCR0(lane)), 0xf03e, val);
	}

	// (dram->registers.mctl_phy.base+MCTL_PHY_ACIOCR0) undocumented
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_ACIOCR0), (1 << 1));

	eye_delay_compensation(dram, para);

	// DQS gating mode
	if (dqs_gating_mode == 1) {
		clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR2), 0xc0, 0);
		clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DQSGMR), 0x107);
	} else if (dqs_gating_mode == 2) {
		clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR2), 0xc0, 0x80);

		clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DQSGMR), 0x107,
			(((readl(dram->registers.mctl_phy.base + MCTL_PHY_DRAMTMG2) >> 16) & 0x1f) - 2) | 0x100);
		clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DXCCR), (1 << 31), (1 << 27));
	} else {
		clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR2), 0x40);
		udelay(10);
		setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR2), 0xc0);
	}

	if (para->dram_type == SUNXI_DRAM_TYPE_LPDDR2 || para->dram_type == SUNXI_DRAM_TYPE_LPDDR3) {
		if (dqs_gating_mode == 1)
			clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DXCCR), 0x080000c0, 0x80000000);
		else
			clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DXCCR), 0x77000000, 0x22000000);
	}

	clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DTCR), 0x0fffffff,
		(para->dram_para2 & (1 << 12)) ? 0x03000001 /* 2 rank */ : 0x01003087 /* 1 rank */);

	if (dram_is_standby_resume(dram)) {
		clrbits_le32((dram->registers.pmu_rtc.base + 0x38U), 0x2);
		udelay(10);
	}

	// Set ZQ config
	clrsetbits_le32(
		(dram->registers.mctl_phy.base + MCTL_PHY_ZQCR), 0x3ffffff, (para->dram_zq & 0x00ffffff) | (1 << 25));

	// Initialise DRAM controller
	if (dqs_gating_mode == 1) {
		writel(0x52, (dram->registers.mctl_phy.base + MCTL_PHY_PIR)); // prep PHY reset + PLL init + z-cal
		writel(0x53, (dram->registers.mctl_phy.base + MCTL_PHY_PIR)); // Go

		while ((readl((dram->registers.mctl_phy.base + MCTL_PHY_PGSR0)) & 0x1) == 0) {
		} // wait for IDONE
		udelay(10);

		// 0x520 = prep DQS gating + DRAM init + d-cal
		if (para->dram_type == SUNXI_DRAM_TYPE_DDR3)
			writel(0x5a0, (dram->registers.mctl_phy.base + MCTL_PHY_PIR)); // + DRAM reset
		else
			writel(0x520, (dram->registers.mctl_phy.base + MCTL_PHY_PIR));
	} else {
		if (!dram_is_standby_resume(dram)) {
			// prep DRAM init + PHY reset + d-cal + PLL init + z-cal
			if (para->dram_type == SUNXI_DRAM_TYPE_DDR3)
				writel(0x1f2, (dram->registers.mctl_phy.base + MCTL_PHY_PIR)); // + DRAM reset
			else
				writel(0x172, (dram->registers.mctl_phy.base + MCTL_PHY_PIR));
		} else {
			// prep PHY reset + d-cal + z-cal
			writel(0x62, (dram->registers.mctl_phy.base + MCTL_PHY_PIR));
		}
	}

	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PIR), 0x1); // GO

	udelay(10);
	while ((readl((dram->registers.mctl_phy.base + MCTL_PHY_PGSR0)) & 0x1) == 0) {
	} // wait for IDONE

	if (dram_is_standby_resume(dram)) {
		clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR3), 0x06000000, 0x04000000);
		udelay(10);

		setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PWRCTL), 0x1);

		while ((readl((dram->registers.mctl_phy.base + MCTL_PHY_STATR)) & 0x7) != 0x3) {
		}

		clrbits_le32((dram->registers.pmu_rtc.base + 0x38U), 0x1);
		udelay(10);

		clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PWRCTL), 0x1);

		while ((readl((dram->registers.mctl_phy.base + MCTL_PHY_STATR)) & 0x7) != 0x1) {
		}

		udelay(15);

		if (dqs_gating_mode == 1) {
			clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR2), 0xc0);
			clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR3), 0x06000000, 0x02000000);
			udelay(1);
			writel(0x401, (dram->registers.mctl_phy.base + MCTL_PHY_PIR));

			while ((readl((dram->registers.mctl_phy.base + MCTL_PHY_PGSR0)) & 0x1) == 0) {
			}
		}
	}

	// Check for training error
	if (readl((dram->registers.mctl_phy.base + MCTL_PHY_PGSR0)) & (1 << 20)) {
		pr_err("ZQ calibration error, check external 240 ohm resistor\n");
		return 0;
	}

	// STATR = Zynq STAT? Wait for status 'normal'?
	while ((readl((dram->registers.mctl_phy.base + MCTL_PHY_STATR)) & 0x1) == 0) {
	}

	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_RFSHCTL0), (1 << 31));
	udelay(10);
	clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_RFSHCTL0), (1 << 31));
	udelay(10);
	setbits_le32((dram->registers.mctl_com.base + MCTL_COM_CCCR), (1 << 31));
	udelay(10);

	clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR3), 0x06000000);

	if (dqs_gating_mode == 1)
		clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_DXCCR), 0xc0, 0x40);

	return 1;
}

/**
 * @brief Calculates the size of a memory rank based on the provided register value.
 * 
 * This function computes the size of a memory rank using the information embedded in 
 * the given register value. The register value is interpreted as follows:
 * - Bits 8-11 (page size): Represents the page size offset.
 * - Bits 4-7 (row width): Represents the row width offset.
 * - Bits 2-3 (bank count): Represents the bank count offset.
 * The function combines these values to calculate the rank size in terms of memory blocks.
 * 
 * The calculation subtracts 14 (representing 1MB = 20 bits, minus an additional 6 bits),
 * and then returns the size of the memory rank as a power of 2.
 * 
 * @param regval The register value containing memory configuration information. The value is assumed to 
 *               be formatted with page size, row width, and bank count information located in specific bit ranges:
 *               - Bits 8-11 (page size)
 *               - Bits 4-7 (row width)
 *               - Bits 2-3 (bank count)
 * 
 * @return The calculated size of the memory rank in bytes as a power of 2 (i.e., 2^bits).
 * 
 * @note The function assumes that the provided register value corresponds to valid memory configuration data 
 *       (i.e., it is already correctly formatted according to the memory controller specifications).
 */
static unsigned int calculate_rank_size(uint32_t regval)
{
	unsigned int bits;

	bits = (regval >> 8) & 0xf; /* Page size - 3 */
	bits += (regval >> 4) & 0xf; /* Row width - 1 */
	bits += (regval >> 2) & 0x3; /* Bank count - 2 */
	bits -= 14; /* 1MB = 20 bits, minus above 6 = 14 */

	return 1U << bits;
}

/**
 * @brief Retrieves the total size of the DRAM.
 * 
 * This function calculates the total size of the DRAM by reading memory configuration 
 * values from two registers (`MCTL_COM_WORK_MODE0` and `MCTL_COM_WORK_MODE1`) and interpreting 
 * the memory rank configurations. It determines whether the system has a single rank, two identical ranks, 
 * or two distinct ranks based on the values read from the registers.
 * 
 * - If the system has a single rank, the size of that rank is returned.
 * - If the system has two identical ranks, the size of one rank is multiplied by two.
 * - If the system has two distinct ranks, the sizes of both ranks are added together.
 * 
 * The function uses the `calculate_rank_size()` helper function to determine the size of individual ranks.
 * 
 * @return The total size of the DRAM in bytes.
 * 
 * @note The function assumes the DRAM configuration is valid and the base addresses 
 *       (`dram->registers.mctl_com.base + MCTL_COM_WORK_MODE0`, `dram->registers.mctl_com.base + MCTL_COM_WORK_MODE1`) are correctly
 *       mapped and accessible in the memory space.
 */
static unsigned int get_dram_size(const sunxi_dram_t *dram)
{
	uint32_t val;
	unsigned int size;

	val = readl((dram->registers.mctl_com.base + MCTL_COM_WORK_MODE0)); /* MCTL_COM_WORK_MODE0 */
	size = calculate_rank_size(val);

	if ((val & 0x3) == 0) /* Single rank */
		return size;

	val = readl((dram->registers.mctl_com.base + MCTL_COM_WORK_MODE1)); /* MCTL_WORK_MODE1 */
	if ((val & 0x3) == 0) /* Two identical ranks */
		return size * 2;

	/* Add sizes of both ranks */
	return size + calculate_rank_size(val);
}

/**
 * @brief Detects the DQS gate state and updates DRAM parameters based on the detected configuration.
 * 
 * This function performs a series of hardware register reads to detect the state of the DQS (Data Strobe) gate 
 * in a DRAM system. It checks the configuration of the DRAM system and modifies the `dram_para2` field of the 
 * `dram_para_t` structure to reflect the detected DRAM parameters, such as rank and DQ (Data Queue) configuration. 
 * Based on the detection, the function will set the appropriate flags for dual rank, single rank, full DQ, or 
 * half DQ memory configurations.
 * 
 * The function reads values from specific registers:
 * - `MCTL_PHY_PGSR0` to check if the DRAM is dual rank.
 * - `MCTL_PHY_DXnGSR0(0)` and `MCTL_PHY_DXnGSR0(1)` to check the state of the DQS gate and determine the DQ configuration.
 * 
 * The detected configuration is then used to update `para->dram_para2`, and appropriate debug messages are logged.
 * 
 * @param para Pointer to the `dram_para_t` structure which holds DRAM configuration parameters.
 * 
 * @return 1 if the DRAM configuration was successfully detected and updated, 0 if no valid configuration was detected.
 * 
 * @note This function assumes that the register addresses (`dram->registers.mctl_phy.base`, `MCTL_PHY_PGSR0`, etc.) are correctly
 *       mapped and accessible in the memory space. It also relies on the presence of specific debug logging 
 *       mechanisms (`pr_debug`).
 */
static int dqs_gate_detect(const sunxi_dram_t *dram, dram_para_t *para)
{
	uint32_t dx0 = 0, dx1 = 0;

	if ((readl(dram->registers.mctl_phy.base + MCTL_PHY_PGSR0) & BIT(22)) == 0) {
		para->dram_para2 = (para->dram_para2 & ~0xf) | BIT(12);
		pr_debug("dual rank and full DQ\n");

		return 1;
	}

	dx0 = (readl(dram->registers.mctl_phy.base + MCTL_PHY_DXnGSR0(0)) & (BIT(24) | BIT(25))) >> 24;
	if (dx0 == 0) {
		para->dram_para2 = (para->dram_para2 & ~0xf) | 0x1001;
		pr_debug("dual rank and half DQ\n");

		return 1;
	}

	if (dx0 == 2) {
		dx1 = (readl(dram->registers.mctl_phy.base + MCTL_PHY_DXnGSR0(1)) & (BIT(24) | BIT(25))) >> 24;
		if (dx1 == 2) {
			para->dram_para2 = para->dram_para2 & ~0xf00f;
			pr_debug("single rank and full DQ\n");
		} else {
			para->dram_para2 = (para->dram_para2 & ~0xf00f) | BIT(0);
			pr_debug("single rank and half DQ\n");
		}

		return 1;
	}

	pr_debug("DQS GATE DX0 state: %lu\n", dx0);
	pr_debug("DQS GATE DX1 state: %lu\n", dx1);

	if ((para->dram_tpr13 & BIT(29)) == 0) {
		return 0;
	}

	return 0;
}

/**
 * @brief Performs a simple write-read test on the DRAM to verify its functionality.
 * 
 * This function writes two distinct patterns to different memory regions in the DRAM and then reads back the
 * written values to check for consistency. The test is performed on half of the specified memory size, with
 * pattern `patt1` written to the first half and pattern `patt2` written to the second half. The function verifies
 * that the read values match the expected patterns at the corresponding addresses. If any mismatch is found, the
 * function logs an error and returns a failure code.
 * 
 * The function works as follows:
 * 1. It calculates the offset as half of the total memory size (`mem_mb`), and uses this offset to write to the
 *    second half of the memory.
 * 2. It writes `patt1` and `patt2` to the first and second halves of the memory, respectively.
 * 3. It reads the values from both halves of the memory and compares them to the expected patterns (`patt1` and `patt2`).
 * 4. If any read value does not match the expected value, an error is logged and the function returns `1` indicating failure.
 * 5. If all values match, the function prints a success message and returns `0` indicating success.
 * 
 * @param mem_mb Total size of the DRAM in megabytes.
 * @param len Number of memory locations (in words) to test.
 * 
 * @return 0 if the test passes (all values match the expected patterns), 1 if any mismatch is found.
 * 
 * @note The function uses the CPU-visible DRAM base supplied by the device
 *       tree and assumes that memory is already initialized.
 */
static int dramc_simple_wr_test(const sunxi_dram_t *dram, unsigned int mem_mb, int len)
{
	unsigned int offs = (mem_mb / 2) << 18; // Half of memory size
	unsigned int patt1 = 0x01234567;
	unsigned int patt2 = 0xfedcba98;
	unsigned int *addr, v1, v2, i;

	// Write pattern1 to the first half of the memory
	addr = (unsigned int *)dram->memory_base;
	for (i = 0; i != len; i++, addr++) {
		writel(patt1 + i, (unsigned long)addr);
		writel(patt2 + i, (unsigned long)(addr + offs));
	}

	// Read back and check pattern1 for the first half and pattern2 for the second half
	addr = (unsigned int *)dram->memory_base;
	for (i = 0; i != len; i++) {
		v1 = readl((unsigned long)(addr + i));
		v2 = patt1 + i;
		if (v1 != v2) {
			pr_err("simple test FAIL\n");
			pr_err("%x != %x at address %p\n", v1, v2, addr + i);
			return 1;
		}
		v1 = readl((unsigned long)(addr + offs + i));
		v2 = patt2 + i;
		if (v1 != v2) {
			pr_err("simple test FAIL\n");
			pr_err("%x != %x at address %p\n", v1, v2, addr + offs + i);
			return 1;
		}
	}

	pr_debug("simple test OK\n");
	return 0;
}

/**
 * @brief Initializes the Vref mode for the memory controller.
 * 
 * This function configures the voltage reference (Vref) settings for the memory controller by modifying the
 * appropriate registers. It uses the `dram_para_t` structure to determine the settings based on the provided
 * configuration parameters.
 * 
 * The function performs the following steps:
 * 1. Checks if a certain bit in `dram_tpr13` is set (bit 17). If it is, the function returns early and does
 *    nothing.
 * 2. Modifies the `MCTL_PHY_IOVCR0` register to set the appropriate I/O voltage reference values based on the
 *    `dram_tpr5` configuration. Only the lower 32 bits of `dram_tpr5` are used for this purpose.
 * 3. If bit 16 in `dram_tpr13` is not set, it modifies the `MCTL_PHY_IOVCR1` register to adjust another set of
 *    voltage reference settings based on the lower 7 bits of `dram_tpr6`.
 * 
 * The function utilizes the `clrsetbits_le32` helper to modify specific bits of the I/O voltage reference control
 * registers without affecting the other bits.
 * 
 * @param para Pointer to the `dram_para_t` structure containing the configuration parameters.
 * 
 * @note The function assumes that the memory controller base address (`dram->registers.mctl_phy.base`) and the corresponding
 *       register offsets (`MCTL_PHY_IOVCR0` and `MCTL_PHY_IOVCR1`) are defined elsewhere in the code. 
 *       Additionally, the function assumes that the `dram_para_t` structure contains valid values for the 
 *       voltage reference configuration.
 */
static void mctl_vrefzq_init(const sunxi_dram_t *dram, dram_para_t *para)
{
	if (para->dram_tpr13 & (1 << 17))
		return;

	clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_IOVCR0), 0x7f7f7f7f, para->dram_tpr5);

	// IOCVR1
	if ((para->dram_tpr13 & (1 << 16)) == 0)
		clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_IOVCR1), 0x7f, para->dram_tpr6 & 0x7f);
}

/**
 * @brief Remap the address/command lines of the package.
 *
 * Only DDR3 and LPDDR2 need it; dram_tpr13 bit 18 selects the alternative
 * DDR3 line order.
 */
static void mctl_phy_ac_remapping(const sunxi_dram_t *dram, const dram_para_t *para)
{
	static const uint8_t ac_map[2][22] = {
		{ 14, 1, 7, 2, 6, 4, 13, 10, 8, 9, 11, 5, 3, 12 },
		{ 19, 4, 18, 2, 6, 3, 5, 7, 12, 8, 13, 10, 9, 0, 0, 0, 22, 1, 11, 17, 21, 20 },
	};
	const uintptr_t com = dram->registers.mctl_com.base;
	const uint8_t *map = ac_map[(para->dram_tpr13 >> 18) & 0x1];
	uint32_t remap0;

	if (para->dram_type == SUNXI_DRAM_TYPE_DDR3) {
		remap0 = (map[0] << 5) | (map[1] << 10) | (map[2] << 15) | (map[3] << 20) | (map[4] << 25);
		writel(remap0, com + MCTL_COM_REMAP0);
		writel(map[5] | (map[6] << 5) | (map[7] << 10) | (map[8] << 15) | (map[9] << 20) | (map[10] << 25),
			com + MCTL_COM_REMAP1);
		writel(map[11] | (map[12] << 5) | (map[13] << 10) | (map[14] << 15) | (map[15] << 20),
			com + MCTL_COM_REMAP2);
		writel(map[16] | (map[17] << 5) | (map[18] << 10) | (map[19] << 15) | (map[20] << 20) | (map[21] << 25),
			com + MCTL_COM_REMAP3);
		writel(remap0 | 0x1, com + MCTL_COM_REMAP0); // enable
	} else if (para->dram_type == SUNXI_DRAM_TYPE_LPDDR2) {
		writel(0x1222a0e0, com + MCTL_COM_REMAP0);
		writel(0x00450cc1, com + MCTL_COM_REMAP1);
		writel(0, com + MCTL_COM_REMAP2);
		writel(0, com + MCTL_COM_REMAP3);
		writel(0x1222a0e1, com + MCTL_COM_REMAP0); // enable
	}
}

/**
 * @brief Set up the arbitration priority and bandwidth limits of the masters.
 */
static void mctl_set_master_priority(const sunxi_dram_t *dram, const dram_para_t *para)
{
	const uintptr_t com = dram->registers.mctl_com.base;
	const uintptr_t phy = dram->registers.mctl_phy.base;
	static const struct {
		uint16_t offset;
		uint32_t value;
	} master[] = {
		{ 0x200, 0x00010000 },
		{ 0x210, 0x01000009 },
		{ 0x214, 0x00500064 },
		{ 0x230, 0x0200000d },
		{ 0x234, 0x00600100 },
		{ 0x240, 0x01000009 },
		{ 0x244, 0x00500064 },
		{ 0x260, 0x00640209 },
		{ 0x264, 0x00200040 },
		{ 0x290, 0x01000009 },
		{ 0x294, 0x00400080 },
		{ 0x470, 0x00000000 },
		{ 0x474, 0x00000000 },
	};

	clrsetbits_le32(com + MCTL_COM_TMR, 0xfff, (para->dram_clk / 2) - 1);
	for (size_t i = 0; i < ARRAY_SIZE(master); i++)
		writel(master[i].value, com + master[i].offset);

	writel(0x0f802f05, phy + MCTL_PHY_SCHED);
	writel(0x0f0000ff, phy + MCTL_PHY_PERFHPR1);
	writel(0x3f00005f, phy + MCTL_PHY_PERFLPR1);
}

/**
 * @brief Initializes the memory controller.
 * 
 * This function performs a three-stage initialization of the memory controller:
 * 1. **First stage**: Initializes the controller to establish the number of ranks and DQ width.
 * 2. **Second stage**: Initializes the controller to determine the actual RAM size.
 * 3. **Third stage**: Finalizes the initialization with the final settings.
 * 
 * The function performs the following operations in sequence:
 * 1. Calls `mctl_sys_init()` to initialize the system parameters.
 * 2. Calls `mctl_vrefzq_init()` to configure the voltage reference settings.
 * 3. Calls `mctl_com_init()` to initialize the memory controller communication settings.
 * 4. Calls `mctl_set_timing_params()` to set the timing parameters for the memory controller.
 * 5. Finally, calls `mctl_channel_init()` to initialize the memory channel with the given parameters.
 * 
 * @param para Pointer to the `dram_para_t` structure that holds the memory controller's configuration parameters.
 * 
 * @return Memory-channel initialization status; zero indicates success.
 * 
 * @note The function assumes that the `mctl_sys_init()`, `mctl_vrefzq_init()`, `mctl_com_init()`, 
 *       `mctl_set_timing_params()`, and `mctl_channel_init()` functions are correctly implemented and
 *       that they are responsible for various aspects of memory controller configuration.
 */
static int mctl_core_init(const sunxi_dram_t *dram, dram_para_t *para)
{
	mctl_sys_init(dram, para);

	mctl_vrefzq_init(dram, para);

	mctl_com_init(dram, para);

	mctl_phy_ac_remapping(dram, para);

	mctl_set_timing_params(dram, para);

	return mctl_channel_init(dram, 0, para);
}

/**
 * @brief Scans and sizes a DRAM device by cycling through address lines to determine the configuration.
 * 
 * This function performs an auto-scan of the DRAM to determine its size by cycling through various address lines
 * and checking if they correspond to real memory addresses or mirrored addresses. The process involves adjusting
 * and testing column, row, and bank bit allocations, and determining the number of address lines for each part.
 * The results are then stored in the `dram_para1` and `dram_para2` parameters.
 * 
 * The procedure follows these steps:
 * 1. Initializes the DRAM controller using `mctl_core_init()`.
 * 2. Sets the rank count based on the DRAM configuration.
 * 3. For each rank, it:
 *    - Configures and tests the row address lines.
 *    - Tests the bank address lines.
 *    - Configures and tests the column address lines.
 * 4. Finally, checks if the configuration for rank 1 differs from rank 0 for dual rank configurations.
 * 
 * The results for row size, bank size, and page size are stored in the `dram_para1` structure, while the 
 * dual rank configuration is updated in `dram_para2`.
 * 
 * @param para Pointer to a `dram_para_t` structure that holds the configuration and result of the DRAM scan.
 * 
 * @return 1 if the DRAM size scan succeeds.
 * @retval 0 If the DRAM initialization failed.
 * 
 * @note The function uses the CPU-visible DRAM base supplied by the device
 *       tree to configure and test the DRAM controller.
 */
/** @brief Fill the 64 words of the pattern that the size scan looks for. */
static void dram_scan_fill(uintptr_t addr)
{
	for (uint32_t i = 0; i < 64; i++)
		writel((i % 2) ? (addr + 4 * i) : ~(addr + 4 * i), addr + 4 * i);
	data_sync_barrier();
}

/** @brief Check whether @p addr mirrors the pattern written at @p pattern_addr. */
static bool dram_scan_is_alias(uintptr_t addr, uintptr_t pattern_addr)
{
	for (uint32_t i = 0; i < 64; i++) {
		const uint32_t expected = (i % 2) ? (pattern_addr + 4 * i) : ~(pattern_addr + 4 * i);

		if (readl(addr + 4 * i) != expected)
			return false;
	}
	return true;
}

/** @brief Change the geometry of a rank and wait until the controller took it. */
static void dram_scan_set_mode(uintptr_t reg, uint32_t clear, uint32_t set)
{
	const uint32_t val = (readl(reg) & ~clear) | set;

	writel(val, reg);
	while (readl(reg) != val) {
	}
}

static int auto_scan_dram_size(const sunxi_dram_t *dram, dram_para_t *para)
{
	const uintptr_t mode0 = dram->registers.mctl_com.base + MCTL_COM_WORK_MODE0;
	const uintptr_t mode1 = dram->registers.mctl_com.base + MCTL_COM_WORK_MODE1;
	const uintptr_t base = dram->memory_base;
	uint32_t rank_count = 1;
	uint32_t rank, i;

	// init core
	if (mctl_core_init(dram, para) == 0) {
		pr_debug("initial error : 0!\n");
		return 0;
	}

	// Set rank_count to 2
	if (((para->dram_para2 >> 12) & 0xf) == 0x1)
		rank_count = 2;

	for (rank = 0; rank < rank_count; rank++) {
		const uintptr_t mode = mode0 + 4 * rank;
		const uint32_t shift = 16 * rank;
		/* where rank 1 shows up depends on the geometry that rank 0 is set to at each step */
		const uintptr_t row_base = base + (rank ? 0x08000000U : 0U);
		const uintptr_t bank_base = base + (rank ? 0x00800000U : 0U);
		const uintptr_t page_base = base + (rank ? 0x04000000U : 0U);

		if (rank == 1) {
			dram_scan_set_mode(mode0, 0xffc, 0x6f0);
			dram_scan_set_mode(mode1, 0xffc, 0x6f1);
		}

		/* write test pattern */
		dram_scan_fill(row_base);

		/* set row mode */
		dram_scan_set_mode(mode, 0xf0c, 0x6f0);
		for (i = 11; i < 16; i++) {
			if (dram_scan_is_alias(row_base + (1U << (i + 2 + 9)), row_base)) /* row-bank-column */
				break;
		}
		pr_debug("rank %u row = %u\n", rank, i);
		para->dram_para1 &= ~(0xffU << (shift + 4));
		para->dram_para1 |= i << (shift + 4);

		/* set bank mode */
		if (rank == 1)
			dram_scan_set_mode(mode0, 0xffc, 0x6a4);
		dram_scan_set_mode(mode, 0xffc, 0x6a4);
		i = dram_scan_is_alias(bank_base + (1U << 11), row_base) ? 0 : 1;
		pr_debug("rank %u bank = %u\n", rank, 4 + i * 4);
		para->dram_para1 &= ~(0xfU << (shift + 12));
		para->dram_para1 |= i << (shift + 12);

		/* set page mode */
		if (rank == 1)
			dram_scan_set_mode(mode0, 0xffc, 0xaa0);
		dram_scan_set_mode(mode, 0xffc, 0xaa0);
		/* Scan per address line, until address wraps (i.e. see shadow) */
		for (i = 9; i < 13; i++) {
			if (dram_scan_is_alias(page_base + (1U << i), row_base))
				break;
		}
		i = (i == 9) ? 0 : (1U << (i - 10));
		pr_debug("rank %u page size = %u KB\n", rank, i);
		para->dram_para1 &= ~(0xfU << shift);
		para->dram_para1 |= i << shift;
	}

	/* check dual rank config */
	if (rank_count == 2) {
		para->dram_para2 &= 0xfffff0ff;
		if ((para->dram_para1 & 0xffff) == (para->dram_para1 >> 16)) {
			pr_debug("rank1 config same as rank0\n");
		} else {
			para->dram_para2 |= 0x1 << 8;
			pr_debug("rank1 config different from rank0\n");
		}
	}
	return 1;
}

/**
 * @brief Automatically scans and detects DRAM rank and DQ width.
 * 
 * This function configures the DRAM controller to test for the number of ranks (1 or 2)
 * and the DQ width (full or half). It sets up the parameters with `dqs_gating_mode` 
 * equal to 1 and enables two ranks. It then configures the controller and performs 
 * tests to detect the rank and width. The function also resets the parameters to their 
 * original values after the scan.
 * 
 * The steps performed by this function are as follows:
 * 1. Save the original values of `dram_tpr13` and `dram_para1` in local variables.
 * 2. Set up the DRAM parameters with a specific configuration (dqs_gating_mode = 1, two ranks).
 * 3. Enable DQS probe mode by modifying the `dram_tpr13` register.
 * 4. Call `mctl_core_init()` to initialize the memory controller with the new configuration.
 * 5. Check if a specific bit in the PHY status register (`PGSR0`) is set, indicating an error.
 * 6. Call `dqs_gate_detect()` to detect the DRAM DQS gating status.
 * 7. If the detection fails, return `0` to indicate the scan was unsuccessful.
 * 8. After the scan, restore the original values of `dram_tpr13` and `dram_para1`.
 * 9. Return `1` to indicate the scan was successful.
 * 
 * @param para Pointer to the `dram_para_t` structure that holds the DRAM parameters to be tested.
 * 
 * @return 1 if rank and width detection succeeds, otherwise 0.
 * 
 * @note This function assumes that `mctl_core_init()` and `dqs_gate_detect()` are properly implemented.
 *       It also assumes that the DRAM controller and PHY registers are accessible and can be modified as needed.
 */
static int auto_scan_dram_rank_width(const sunxi_dram_t *dram, dram_para_t *para)
{
	unsigned int s1 = para->dram_tpr13;
	unsigned int s2 = para->dram_para1;

	para->dram_para1 = 0x00b000b0;
	para->dram_para2 = (para->dram_para2 & ~0xf) | (1 << 12);

	/* set DQS probe mode */
	para->dram_tpr13 = (para->dram_tpr13 & ~0x8) | (1 << 2) | (1 << 0);

	mctl_core_init(dram, para);

	if (readl((dram->registers.mctl_phy.base + MCTL_PHY_PGSR0)) & (1 << 20))
		return 0;

	if (dqs_gate_detect(dram, para) == 0)
		return 0;

	para->dram_tpr13 = s1;
	para->dram_para1 = s2;

	return 1;
}

/**
 * @brief Automatically scans and configures the SDRAM topology.
 * 
 * This function determines the SDRAM topology by performing a series of scans. 
 * First, it scans and establishes the number of ranks and the DQ width. Then, it 
 * scans the SDRAM address lines to determine the size of each rank. After the scan, 
 * it updates the `dram_tpr13` register to reflect that the SDRAM topology has been 
 * successfully detected. The updated value of `dram_tpr13` ensures that the auto-scan 
 * is not repeated upon a re-initialization.
 * 
 * The function follows these steps:
 * 1. If the `dram_tpr13` register does not indicate that the number of ranks and DQ width
 *    have been determined (bit 14 not set), it calls `auto_scan_dram_rank_width()` to perform 
 *    the scan. If the scan fails, it logs an error message and returns `0`.
 * 2. If the `dram_tpr13` register does not indicate that the size of each rank is known 
 *    (bit 0 not set), it calls `auto_scan_dram_size()` to determine the size of each rank. 
 *    If the scan fails, it logs an error message and returns `0`.
 * 3. If bit 15 of `dram_tpr13` is not set, it sets the appropriate bits in `dram_tpr13` 
 *    to indicate that the SDRAM topology is now known.
 * 
 * @param para Pointer to the `dram_para_t` structure that holds the SDRAM parameters.
 * 
 * @return 1 if the SDRAM configuration was successfully determined,
 *             or `0` if an error occurred during the scan.
 * 
 * @note The function assumes that `auto_scan_dram_rank_width()` and `auto_scan_dram_size()` 
 *       are properly implemented and return `0` on failure and non-zero on success.
 * 
 * @warning The function logs errors if the rank, width, or size detection fails, and it 
 *          ensures that re-initialization will not repeat the auto-scan if the SDRAM 
 *          topology is already known.
 */
static int auto_scan_dram_config(const sunxi_dram_t *dram, dram_para_t *para)
{
	if (((para->dram_tpr13 & BIT(14)) == 0) && (auto_scan_dram_rank_width(dram, para) == 0)) {
		pr_err("ERROR: auto scan dram rank & width failed\n");
		return 0;
	}

	if (((para->dram_tpr13 & BIT(0)) == 0) && (auto_scan_dram_size(dram, para) == 0)) {
		pr_err("ERROR: auto scan dram size failed\n");
		return 0;
	}

	if ((para->dram_tpr13 & BIT(15)) == 0)
		para->dram_tpr13 |= BIT(14) | BIT(13) | BIT(0);

	return 1;
}

/**
 * @brief Initializes the DRAM controller and configures memory parameters.
 * 
 * This function initializes the DRAM controller and configures various settings 
 * based on the provided `dram_para_t` structure. It configures the DRAM clock, 
 * type, ZQ calibration, SDRAM size, hardware auto-refresh, ODT (On Die Termination) 
 * settings, and more. The function also ensures that the DRAM controller is properly 
 * initialized for the specified memory type (DDR2, DDR3, LPDDR2, LPDDR3, etc.).
 * 
 * The following steps are performed:
 * 1. Prints out the DRAM boot info, clock speed, and type.
 * 2. Checks and configures the ZQ calibration based on the DRAM parameters.
 * 3. If the DRAM auto-scan is not already performed, it invokes `auto_scan_dram_config` 
 *    to scan and configure the DRAM topology.
 * 4. Initializes the core controller using `mctl_core_init`.
 * 5. Retrieves and sets the DRAM size. The size can be forced by the `dram_para2` parameter.
 * 6. Configures hardware auto-refresh settings if specified.
 * 7. Adjusts settings based on the DRAM type (e.g., LPDDR3 ODT delay, HDR/DDR dynamic).
 * 8. Disables ZQ calibration and sets the appropriate configurations for VTF and PAD hold.
 * 9. Enables all DRAM masters and performs simple write tests if necessary.
 * 
 * @param type The type of DRAM to initialize (not used in the function body, but typically 
 *             used to specify DDR2, DDR3, LPDDR2, etc.).
 * @param para Pointer to a `dram_para_t` structure containing DRAM configuration parameters, 
 *             such as clock, type, ODT settings, and other controller parameters.
 * 
 * @return The initialized DRAM size in MiB on success,
 *             or 0 if initialization fails.
 * 
 * @note This function assumes that all registers are mapped to their correct memory locations.
 *       The ZQ calibration and other settings might depend on the specific hardware 
 *       configuration and DRAM type.
 * 
 * @warning The function assumes that the proper base addresses and control registers for 
 *          the DRAM controller are defined and accessible in the system.
 */
static int init_DRAM(sunxi_dram_t *dram, int type, dram_para_t *para)
{
	uint32_t rc, mem_size_mb;

	pr_debug("BOOT DRIVE INFO: %s\n", "V1.05");
	pr_debug("= %d MHz\n", para->dram_clk);
	pr_debug("Type = %d (2:DDR2,3:DDR3)\n", para->dram_type);
	if ((para->dram_odt_en & 0x1) == 0)
		pr_debug("read ODT off\n");
	else
		pr_debug("ZQ value: 0x%x\n", para->dram_zq);

	/*
	 * The vendor driver only sets up ZQ when this PRCM word reads 2; what the
	 * word encodes is not documented (it reads 0x99 on the Avaota F1).
	 */
	if (readl(dram->registers.r_prcm.base + 0x40U) != 2U) {
		writel(0, (dram->registers.pmu_rtc.base + 0x38U));
		udelay(1);
		writel(0, (dram->registers.pmu_rtc.base + 0x3cU));
		udelay(1);
	} else if (para->dram_tpr13 & (1 << 16)) {
		pr_debug("only have internal ZQ\n");
		setbits_le32((dram->registers.sysctrl.base + 0x160U), (1 << 8));
		writel(0, (dram->registers.sysctrl.base + 0x168U));
		udelay(10);
	} else {
		writel(0, (dram->registers.pmu_rtc.base + 0x38U));
		udelay(1);
		writel(0, (dram->registers.pmu_rtc.base + 0x3cU));
		udelay(1);
		clrbits_le32((dram->registers.sysctrl.base + 0x160U), 0x3);
		udelay(10);
		clrsetbits_le32((dram->registers.sysctrl.base + 0x160U), (BIT(8) | BIT(2)), BIT(1));
		udelay(10);
		setbits_le32((dram->registers.sysctrl.base + 0x160U), BIT(0));
		udelay(20);
		pr_debug("ZQ value = 0x%08x\n", readl((dram->registers.sysctrl.base + 0x16cU)));
	}

	/* Set SDRAM controller auto config */
	if ((para->dram_tpr13 & (1 << 0)) == 0) {
		if (auto_scan_dram_config(dram, para) == 0) {
			pr_err("auto_scan_dram_config() FAILED\n");
			return 0;
		}
	}

	/* report ODT */
	rc = para->dram_mr1;
	if ((rc & 0x44) == 0)
		pr_debug("ODT off\n");
	else
		pr_debug("ODT value: 0x%08x\n", rc);

	/* Init core, final run */
	if (mctl_core_init(dram, para) == 0) {
		pr_debug("initialisation error: 1\n");
		return 0;
	}

	/* Get SDRAM size
     * You can set dram_para2 to force set the dram size
     */
	rc = para->dram_para2;
	if (rc & (1 << 31)) {
		rc = (rc >> 16) & ~(1 << 15);
	} else {
		rc = get_dram_size(dram);
		pr_info("size = %uMB\n", rc);
		para->dram_para2 = (para->dram_para2 & 0xffffU) | rc << 16;
	}
	mem_size_mb = rc;

	/* Enable hardware auto refresh */
	if (para->dram_tpr13 & (1 << 30)) {
		rc = para->dram_tpr8;
		if (rc == 0)
			rc = 0x10000200;
		writel(rc, (dram->registers.mctl_phy.base + MCTL_PHY_ASRTC));
		writel(0x40a, (dram->registers.mctl_phy.base + MCTL_PHY_ASRC));
		setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PWRCTL), (1 << 0));
		pr_debug("Enable Auto SR\n");
	} else {
		clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_ASRTC), 0xffff);
		clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PWRCTL), 0x1);
	}

	/* Set HDR/DDR dynamic */
	if ((para->dram_tpr13 & (1 << 9)) || para->dram_type == SUNXI_DRAM_TYPE_LPDDR2)
		clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR0), 0xf000, 0x5000);
	else
		clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR0), 0xf000);

	/* Disable ZQ calibration */
	setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_ZQCR), (1 << 31));

	/* Set VTF feature */
	if (para->dram_tpr13 & (1 << 8))
		writel(readl((dram->registers.mctl_phy.base + MCTL_PHY_VTFCR)) | 0x300,
			(dram->registers.mctl_phy.base + MCTL_PHY_VTFCR));

	/* Set PAD Hold */
	if (para->dram_tpr13 & (1 << 26))
		clrbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR2), (1 << 13));
	else
		setbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_PGCR2), (1 << 13));

	/* Set LPDDR3 ODT delay */
	if (para->dram_type == SUNXI_DRAM_TYPE_LPDDR3)
		clrsetbits_le32((dram->registers.mctl_phy.base + MCTL_PHY_ODTCFG), 0xf0000, 0x10000);

	if ((para->dram_tpr13 & (1 << 27)) == 0)
		mctl_set_master_priority(dram, para);

	dram_enable_all_master(dram);
	if ((para->dram_tpr13 & (1 << 28)) && !dram_is_standby_resume(dram)) {
		if (dramc_simple_wr_test(dram, mem_size_mb, 4096))
			return 0;
	}

	return mem_size_mb;
}

/**
 * @brief Initializes the DRAM with the given parameters.
 * 
 * This function initializes the DRAM using the provided parameters encapsulated
 * in the `dram_para_t` structure. It calls the `init_DRAM` function to perform 
 * the actual initialization and returns the result.
 * 
 * @param dram A pointer to the DRAM instance containing the `dram_para_t`
 *             initialization parameters.
 * 
 * @return The result of `init_DRAM()`, which
 *                  represents the size of the initialized DRAM in MB. A return 
 *                  value of 0 indicates failure.
 */
uint32_t sunxi_dram_init(sunxi_dram_t *dram)
{
	if (dram == NULL || dram->parameter_count < sizeof(dram_para_t) / sizeof(uint32_t))
		return 0U;

	sun300iw1_dram_set_defaults(dram);
	if (dram->memory_size < sizeof(uint32_t))
		return 0U;

	dram->size = init_DRAM(dram, 0, (dram_para_t *)dram->parameters);
	return dram->size;
};

DT2C_DRIVER_COMPAT("allwinner,sunxi-dram");
