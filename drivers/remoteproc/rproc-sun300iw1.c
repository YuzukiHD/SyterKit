/* SPDX-License-Identifier: GPL-2.0+ */
#define pr_fmt(fmt) "rproc-sun300iw1: " fmt

/**
 * @file rproc-sun300iw1.c
 * @brief Sun300iw1 A27L2 remote processor bring-up.
 *
 * Implements the remoteproc start callback that powers on, clocks and
 * releases the secondary A27L2 core from reset.
 */

#include <stdint.h>

#include <cache.h>
#include <driver.h>
#include <drivers/remoteproc/remoteproc.h>
#include <dt2c/driver.h>
#include <interrupt.h>
#include <io.h>
#include <timer.h>

#include <drivers/clk/sun300iw1/reg.h>

#define A27L_WFI_MODE_REG    0x4U
#define A27L_START_ADDR_REG  0x204U
#define A27L_WAKEUP_CTRL_REG 0x64U
#define A27L_WAKEUP_EN	     (1U << 8)

/**
 * @brief Register resource indices used by the A27L2 remote processor.
 */
enum sun300iw1_a27l2_register {
	SUN300IW1_A27L2_PMU_AON,
	SUN300IW1_A27L2_CCU_AON,
	SUN300IW1_A27L2_CCU_APP,
	SUN300IW1_A27L2_CFG,
};

/**
 * @brief Start the secondary A27L2 (Andes RISC-V) core.
 *
 * Enables the A27L2 wake-up control, configures the module clock and reset
 * controls, writes back and switches off the E907 caches (T-Head MHCR) and releases the core from
 * reset at the configured entry address.
 *
 * @param[in] remoteproc Remote processor descriptor holding the register
 *                       bases and the entry point.
 * @return DRIVER_OK on success, or DRIVER_ERROR_INVALID if no entry point
 *         is configured or the core is already running.
 */
static int sun300iw1_a27l2_start(sunxi_remoteproc_t *remoteproc)
{
	uint32_t cache_flags = 0x103fU;
	uint32_t clock;
	uintptr_t pmu_aon = remoteproc->registers[SUN300IW1_A27L2_PMU_AON].base;
	uintptr_t ccu_aon = remoteproc->registers[SUN300IW1_A27L2_CCU_AON].base;
	uintptr_t ccu_app = remoteproc->registers[SUN300IW1_A27L2_CCU_APP].base;
	uintptr_t cfg = remoteproc->registers[SUN300IW1_A27L2_CFG].base;

	if (remoteproc->entry == 0U)
		return DRIVER_ERROR_INVALID;
	/* Resetting a running A27L2 can cut off a DRAM transaction and hang the bus, so it is started only once. */
	if (readl(ccu_app + BUS_Reset1_REG) & BUS_Reset1_REG_A27_RSTN_SW_CLEAR_MASK)
		return DRIVER_ERROR_INVALID;

	interrupt_disable();
	setbits_le32(pmu_aon + A27L_WAKEUP_CTRL_REG, A27L_WAKEUP_EN);
	/* As the vendor boot code does, the core leaves reset on HOSC; the configured clock is restored afterwards. */
	clock = readl(ccu_aon + A27L2_CLK_REG);
	writel(A27L2_CLK_REG_A27L2_CLK_EN_CLOCK_IS_ON << A27L2_CLK_REG_A27L2_CLK_EN_OFFSET, ccu_aon + A27L2_CLK_REG);
	writel(CCU_A27L2_MTCLK_EN, ccu_app + CCU_A27L2_MTCLK_REG);
	clrsetbits_le32(ccu_app + CCU_APP_CLK_REG, CCU_APP_CLK_REG_A27L2_BUSCLKDIV_CLEAR_MASK,
		CCU_APP_CLK_REG_A27L2_BUSCLKDIV_DIV2 << CCU_APP_CLK_REG_A27L2_BUSCLKDIV_OFFSET |
			CCU_APP_CLK_REG_A27_MSGBOX_HCLKEN_CLOCK_IS_ON << CCU_APP_CLK_REG_A27_MSGBOX_HCLKEN_OFFSET |
			CCU_APP_CLK_REG_A27L2_CFG_CLKEN_CLOCK_IS_ON << CCU_APP_CLK_REG_A27L2_CFG_CLKEN_OFFSET);

	/* The E907 data cache is switched off below, write its dirty lines back first. */
	flush_dcache_all();
	/* MHCR is T-Head custom CSR 0x7c1. */
	csr_clear(0x7c1, cache_flags);
	udelay(10);

	/* Bring up the configuration block and program the entry while the core is still in reset. */
	setbits_le32(ccu_app + BUS_Reset1_REG,
		BUS_Reset1_REG_A27_CFG_RSTN_SW_DE_ASSERT << BUS_Reset1_REG_A27_CFG_RSTN_SW_OFFSET |
			BUS_Reset1_REG_A27_MSGBOX_RSTN_SW_DE_ASSERT << BUS_Reset1_REG_A27_MSGBOX_RSTN_SW_OFFSET |
			BUS_Reset1_REG_PRESETN_TWI2_SW_DE_ASSERT << BUS_Reset1_REG_PRESETN_TWI2_SW_OFFSET);
	writel((uint32_t)remoteproc->entry, cfg + A27L_START_ADDR_REG);
	writel(0U, cfg + A27L_WFI_MODE_REG);
	while (readl(cfg + A27L_START_ADDR_REG) != (uint32_t)remoteproc->entry)
		;
	setbits_le32(
		ccu_app + BUS_Reset1_REG, BUS_Reset1_REG_A27_RSTN_SW_DE_ASSERT << BUS_Reset1_REG_A27_RSTN_SW_OFFSET);
	udelay(10);
	writel(clock | (A27L2_CLK_REG_A27L2_CLK_EN_CLOCK_IS_ON << A27L2_CLK_REG_A27L2_CLK_EN_OFFSET),
		ccu_aon + A27L2_CLK_REG);
	return DRIVER_OK;
}

/**
 * @brief A27L2 remote processor operations exposed to the remoteproc core.
 */
const sunxi_remoteproc_ops_t sunxi_remoteproc_ops = {
	.start = sun300iw1_a27l2_start,
};

DT2C_DRIVER_COMPAT("allwinner,sun300iw1-a27l2");
