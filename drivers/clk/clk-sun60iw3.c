/* SPDX-License-Identifier: GPL-2.0+ */
#define pr_fmt(fmt) "clk-sun60iw3: " fmt

/**
 * @file clk-sun60iw3.c
 * @brief Clock driver for the Allwinner sun60iw3 (A735) SoC.
 *
 * Selects the 24-MHz reference for the peripheral PLLs and, when the board
 * runs from a 26-MHz oscillator, raises the CPU cluster PLLs. The 19.2-MHz
 * and 24-MHz profiles keep the BROM clock setup unchanged, matching the
 * vendor SPL.
 */

#include <io.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <types.h>

#include <timer.h>

#include <log.h>

#include <drivers/clk/clk.h>
#include <drivers/clk/sun60iw3/reg.h>

/**
 * @struct pll_reg_config
 * @brief Describes a PLL control register used for the parent clock select.
 */
struct pll_reg_config {
	uint32_t reg_addr; /**< PLL control register offset. */
};

static const struct pll_reg_config pll_ctrl_regs[] = {
	{ PLL_PERI0_CTRL_REG }, { PLL_PERI1_CTRL_REG }, { PLL_GPU0_CTRL_REG },
	{ PLL_VIDEO0_CTRL_REG }, { PLL_VIDEO1_CTRL_REG }, { PLL_VIDEO2_CTRL_REG },
	{ PLL_VE0_CTRL_REG },	 { PLL_AUDIO0_CTRL_REG }, { PLL_AUDIO1_CTRL_REG },
	{ PLL_NPU_CTRL_REG },
};

/**
 * @struct core_pll_freq_fact
 * @brief CPU PLL divider factors.
 */
typedef struct {
	int FactorN;
	int FactorM0;
	int FactorM1;
	int FactorP;
} core_pll_freq_fact;

/**
 * @brief Select the 24-MHz reference clock for all peripheral PLLs.
 */
static void set_pll_parent(void)
{
	for (size_t i = 0; i < sizeof(pll_ctrl_regs) / sizeof(pll_ctrl_regs[0]); i++)
		setbits_le32(SUNXI_CCU_BASE + pll_ctrl_regs[i].reg_addr, BIT(PLL_FREF_SEL_BIT));
}

/**
 * @brief Select REFPLL 24 MHz as the R CCU APBS1 parent.
 */
static void set_apbs1_parent(void)
{
	clrsetbits_le32(R_CCU_APBS1_REG, 0x7U << 24, 0x4U << 24);
}

/**
 * @brief Read the configured high-speed oscillator frequency.
 * @return 19, 24 or 26 MHz according to the RTC XO control register.
 */
static uint32_t sun60iw3_hosc_rate_mhz(void)
{
	uint32_t value = read32(RTC_XO_CONTROL0_REG);

	if ((value & HOSC_19_2M) && !(value & HOSC_26M))
		return 19U;
	if ((value & HOSC_26M) && !(value & HOSC_19_2M))
		return 26U;
	return 24U;
}

/**
 * @brief Re-tune an already running CPU PLL.
 *
 * Switches the PLL clock mux to HOSC, clears the output gate and lock
 * enable, programs the factors, waits for the update and lock bits, then
 * gates the output back on.
 *
 * @param[in] cpux PLL control register address.
 * @param[in] pll  Divider factors to program.
 */
static void set_pll(uintptr_t cpux, const core_pll_freq_fact *pll)
{
	uint32_t reg_val;
	uint32_t i;

	/* Change the CPU clock source to HOSC. */
	reg_val = read32(cpux + 0x1c);
	reg_val &= ~(0x3U << 24);
	write32(cpux + 0x1c, reg_val);

	/* Disable the PLL output gate. */
	clrbits_le32(cpux, BIT(PLL_CPU_CTRL_REG_PLL_OUTPUT_GATE_OFFSET));

	reg_val = read32(cpux);
	reg_val &= ~((0x3U << 20) | (0xfU << 16) | (0xffU << 8) | (0xfU << 0));
	reg_val |= ((uint32_t)pll->FactorM0 << 20) | ((uint32_t)pll->FactorP << 16) |
		   ((uint32_t)pll->FactorN << 8) | (uint32_t)pll->FactorM1;
	write32(cpux, reg_val);

	clrbits_le32(cpux, BIT(PLL_CPU_CTRL_REG_LOCK_ENABLE_OFFSET));
	setbits_le32(cpux, BIT(PLL_CPU_CTRL_REG_LOCK_ENABLE_OFFSET));

	setbits_le32(cpux, PLL_UPDATE_FLAG);
	do {
		reg_val = read32(cpux);
	} while (reg_val & PLL_UPDATE_FLAG);

	for (i = 0; i < 3U; i++) {
		do {
			reg_val = read32(cpux);
		} while (!(reg_val & PLL_LOCK_FLAG));
	}

	udelay(20);
	setbits_le32(cpux, BIT(PLL_CPU_CTRL_REG_PLL_OUTPUT_GATE_OFFSET));
}

/**
 * @brief Enable a CPU PLL and program its factors.
 *
 * @param[in] cpux PLL control register address.
 * @param[in] pll  Divider factors to program.
 */
static void enable_pll(uintptr_t cpux, const core_pll_freq_fact *pll)
{
	uint32_t reg_val;
	uint32_t i;

	setbits_le32(cpux, BIT(PLL_CPU_CTRL_REG_PLL_OUTPUT_GATE_OFFSET));

	reg_val = read32(cpux);
	reg_val &= ~((0x3U << 20) | (0xfU << 16) | (0xffU << 8) | (0xfU << 0));
	reg_val |= ((uint32_t)pll->FactorM0 << 20) | ((uint32_t)pll->FactorP << 16) |
		   ((uint32_t)pll->FactorN << 8) | (uint32_t)pll->FactorM1;
	write32(cpux, reg_val);
	udelay(20);

	setbits_le32(cpux, BIT(PLL_CPU_CTRL_REG_PLL_EN_OFFSET));
	setbits_le32(cpux, BIT(PLL_CPU_CTRL_REG_LOCK_ENABLE_OFFSET));

	setbits_le32(cpux, PLL_UPDATE_FLAG);
	do {
		reg_val = read32(cpux);
	} while (reg_val & PLL_UPDATE_FLAG);

	for (i = 0; i < 3U; i++) {
		do {
			reg_val = read32(cpux);
		} while (!(reg_val & PLL_LOCK_FLAG));
	}

	udelay(20);
}

/**
 * @brief Program the CPU PLLs for a 26-MHz oscillator.
 *
 * The BROM clock plan for the 26-MHz profile leaves the clusters at the
 * oscillator rate, so the SPL has to bring up the CPU_L, CPU_B and DSU PLLs
 * and switch the cluster muxes over before returning.
 */
static void set_pll_cpux_axi_26m(void)
{
	core_pll_freq_fact pll;
	uint32_t reg_val;

	/* Step 1: move every CPU clock source to HOSC. */
	reg_val = read32(CHIP_PLL_CPU_L_CLK_REG);
	reg_val &= ~(0x7U << 24);
	reg_val |= 0x0U << 24;
	reg_val &= ~(0x3U << 16);
	reg_val |= 0x0U << 16;
	write32(CHIP_PLL_CPU_L_CLK_REG, reg_val);
	udelay(20);

	reg_val = read32(CHIP_PLL_CPU_B_CLK_REG);
	reg_val &= ~(0x7U << 24);
	reg_val |= 0x0U << 24;
	reg_val &= ~(0x3U << 16);
	reg_val |= 0x0U << 16;
	write32(CHIP_PLL_CPU_B_CLK_REG, reg_val);
	udelay(20);

	reg_val = read32(CHIP_PLL_DSU_CLK_REG);
	reg_val &= ~(0x7U << 24);
	reg_val |= 0x0U << 24;
	reg_val &= ~(0x3U << 16);
	reg_val |= 0x0U << 16;
	reg_val &= ~0x3U;
	write32(CHIP_PLL_DSU_CLK_REG, reg_val);
	udelay(20);

	/* Step 2: program all CPU PLL frequencies (2.028 GHz). */
	pll.FactorM0 = 0;
	pll.FactorN = 0x4e;
	pll.FactorM1 = 0;
	pll.FactorP = 0;
	set_pll(CHIP_PLL_CPU_L_CTRL_REG, &pll);
	pr_debug("cpul clk 0x%08x\n", read32(CHIP_PLL_CPU_L_CTRL_REG));

	pll.FactorN = 0x14; /* 520 MHz first to lock reliably. */
	pll.FactorM0 = 0;
	pll.FactorM1 = 0;
	pll.FactorP = 0;
	enable_pll(CHIP_PLL_CPU_B_CTRL_REG, &pll);
	pll.FactorN = 0x4e;
	set_pll(CHIP_PLL_CPU_B_CTRL_REG, &pll);
	pr_debug("cpub clk 0x%08x\n", read32(CHIP_PLL_CPU_B_CTRL_REG));

	pll.FactorN = 0x4e;
	pll.FactorM0 = 0;
	pll.FactorM1 = 0;
	pll.FactorP = 0;
	set_pll(CHIP_PLL_CPU_DSU_CTRL_REG, &pll);
	pr_debug("dsu clk 0x%08x\n", read32(CHIP_PLL_CPU_DSU_CTRL_REG));

	/* Step 3: switch every cluster back to its PLL, divided by two. */
	reg_val = read32(CHIP_PLL_CPU_L_CLK_REG);
	reg_val &= ~(0x7U << 24);
	reg_val |= 0x3U << 24;
	reg_val &= ~(0x3U << 16);
	reg_val |= 0x1U << 16;
	write32(CHIP_PLL_CPU_L_CLK_REG, reg_val);
	udelay(20);

	reg_val = read32(CHIP_PLL_CPU_B_CLK_REG);
	reg_val &= ~(0x7U << 24);
	reg_val |= 0x3U << 24;
	reg_val &= ~(0x3U << 16);
	reg_val |= 0x1U << 16;
	write32(CHIP_PLL_CPU_B_CLK_REG, reg_val);
	udelay(20);

	reg_val = read32(CHIP_PLL_DSU_CLK_REG);
	reg_val &= ~(0x7U << 24);
	reg_val |= 0x3U << 24;
	reg_val &= ~(0x3U << 16);
	reg_val |= 0x1U << 16;
	reg_val &= ~0x3U;
	write32(CHIP_PLL_DSU_CLK_REG, reg_val);
	udelay(20);
}

/**
 * @brief Initialize the SoC clocks.
 *
 * Selects the PLL reference clocks and programs the CPU cluster PLLs only
 * for the 26-MHz oscillator profile.
 */
void sunxi_clk_init(void)
{
	set_pll_parent();

	if (sun60iw3_hosc_rate_mhz() == 26U)
		set_pll_cpux_axi_26m();

	set_apbs1_parent();
}

/**
 * @brief Prepare clocks that must be running before the main clock init.
 *
 * The UART module gate alone is not enough on this SoC: the bus clock is
 * fed by APB_UART, which the Boot ROM may leave disabled when the payload is
 * entered through FEL.  Select the 24 MHz system clock with a divide-by-one
 * factor and force the master gate on, matching the vendor clock tree.
 *
 * The R_CCU bus is also moved to the fixed 24 MHz REFPLL so peripherals
 * behind it, such as R_TWI0, see the rate their device tree describes.
 */
void sunxi_clk_preinit(void)
{
	uint32_t value;

	set_pll_parent();
	set_apbs1_parent();

	value = read32(SUNXI_CCU_BASE + APB_UART_CLK_REG);
	value &= ~(APB_UART_CLK_SRC_SEL_MASK | APB_UART_CLK_FACTOR_M_MASK);
	write32(SUNXI_CCU_BASE + APB_UART_CLK_REG, value);

	value = read32(SUNXI_CCU_BASE + APB_UART_MAT_CLK_GATE_EN_REG);
	value |= APB_UART_MAT_GATE_SW_EN;
	value &= ~APB_UART_MAT_GATE_AUTO_EN;
	write32(SUNXI_CCU_BASE + APB_UART_MAT_CLK_GATE_EN_REG, value);

	pr_debug("APB UART clk = 0x%08x, gate = 0x%08x\n", read32(SUNXI_CCU_BASE + APB_UART_CLK_REG),
		 read32(SUNXI_CCU_BASE + APB_UART_MAT_CLK_GATE_EN_REG));
}

/**
 * @brief Reset the SoC clocks to their default state.
 *
 * No clock reset is required on sun60iw3, so this is an empty stub.
 */
void sunxi_clk_reset(void)
{
}

/**
 * @brief Dump the current SoC clock configuration.
 *
 * Prints the oscillator frequency; the full clock tree is left to the
 * vendor firmware, which owns the DFS tables.
 */
void sunxi_clk_dump(void)
{
	pr_debug("PLL HOSC Type = %uMHz\n", sun60iw3_hosc_rate_mhz());
}
