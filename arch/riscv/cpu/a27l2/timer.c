/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file timer.c
 * @brief A27L2 time base: the machine timer of the Andes PLMT.
 *
 * The counter runs from the high-speed oscillator once its clock is enabled,
 * which the arch_boot payload does before releasing the core.
 */

#include <stdint.h>

#include <io.h>
#include <timer.h>

#define A27L2_PLMT_MTIME_LO 0x48400000U
#define A27L2_PLMT_MTIME_HI 0x48400004U

uint64_t get_arch_counter(void)
{
	uint32_t upper, lower;

	do {
		upper = readl(A27L2_PLMT_MTIME_HI);
		lower = readl(A27L2_PLMT_MTIME_LO);
	} while (upper != readl(A27L2_PLMT_MTIME_HI));

	return ((uint64_t)upper << 32) | lower;
}
