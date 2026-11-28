/* SPDX-License-Identifier: GPL-2.0+ */
#define pr_fmt(fmt) "sun60iw3: " fmt

/**
 * @file sun60iw3.c
 * @brief sun60iw3 (A735) UFS host variant.
 *
 * Provides the sun60iw3 UFS PHY and clock variant configuration and reads the
 * PHY calibration words from the SID eFuse SRAM. The A735 eFuse layout packs
 * the calibration nibbles differently from sun60iw2, so the two raw words are
 * unpacked into the shared decoder's lane/rate layout here.
 */

#include <dt-bindings/soc/sun60iw3.h>
#include <log.h>
#include <drivers/sid/sid.h>
#include <drivers/ufs/host/sunxi.h>
#include <dt-compatible/sid-dt.h>

/** @brief sun60iw3 UFS PHY and clock variant configuration. */
static const struct sunxi_ufs_variant sun60iw3_ufs_variant = {
	.cal_low_offset = 0x48U,
	.cal_high_offset = 0x4cU,
	.ext_res_ctrl = SUNXI_SYSCTRL_BASE + 0x160U,
	.ext_res1_ctrl = SUNXI_SYSCTRL_BASE + 0x168U,
	.has_ext_res_cal = true,
};

/**
 * @brief Return the board-selected Sunxi UFS variant configuration.
 * @return A constant variant descriptor for sun60iw3.
 */
const struct sunxi_ufs_variant *sunxi_ufs_get_variant(void)
{
	return &sun60iw3_ufs_variant;
}

/**
 * @brief Read and decode the UFS PHY calibration words from eFuse SRAM.
 *
 * The vendor layout stores the first calibration word at eFuse offset 0x48
 * and the second at 0x4c. They are recombined into the low/high word pair
 * consumed by the common decoder:
 *
 *   low  = first  << 16
 *   high = (first >> 16) | (second << 16)
 *
 * @param[out] cal Receives the decoded PLL and lane calibration values.
 * @return Zero on success, otherwise a UFS host-controller error code.
 */
int sunxi_get_cal_words(struct sunxi_ufs_cal_words *cal)
{
	const struct sunxi_ufs_variant *variant = sunxi_ufs_get_variant();
	sunxi_sid_t sid;
	uint32_t first;
	uint32_t second;
	uint32_t low;
	uint32_t high;
	int ret;

	if (!cal || !variant) {
		pr_err("PHY: invalid calibration request\n");
		return UFSHC_ERR_INVALID;
	}
	ret = sunxi_sid_dt_read_alias(&sid, "sid0");
	if (ret != DRIVER_OK) {
		pr_err("PHY: SID configuration failed ret=%d\n", ret);
		return UFSHC_ERR_INVALID;
	}
	first = sunxi_efuse_sram_read(&sid, variant->cal_low_offset);
	second = sunxi_efuse_sram_read(&sid, variant->cal_high_offset);
	low = first << 16;
	high = ((first >> 16) & 0xffffU) | ((second << 16) & 0xffff0000U);
	ufs_debug("UFS PHY: calibration words first=0x%08x second=0x%08x\n", first, second);
	ret = sunxi_decode_cal_words(cal, low, high);
	if (ret)
		pr_err("PHY: calibration decode failed ret=%d\n", ret);
	else
		ufs_debug("UFS PHY: calibration PLL(A/B)=0x%02x/0x%02x AFE0(att/ctle)=0x%02x/0x%02x "
			  "AFE1(att/ctle)=0x%02x/0x%02x\n",
			cal->pll_rate_a, cal->pll_rate_b, cal->att_lane0, cal->ctle_lane0, cal->att_lane1,
			cal->ctle_lane1);
	return ret;
}
