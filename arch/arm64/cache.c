/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file cache.c
 * @brief AArch64 cache maintenance and cache-control operations.
 *
 * The implementation uses CTR_EL0 to derive cache-line sizes, CLIDR_EL1 and
 * CCSIDR_EL1 for set/way maintenance, and the DC/IC maintenance instructions
 * for by-address and by-set operations. SCTLR access is delegated to the MMU
 * helpers so the current exception level is always selected correctly.
 */

#include <stdint.h>

#include "barrier.h"
#include "cache.h"
#include "mmu.h"

#define SCTLR_C_BIT 2U
#define SCTLR_I_BIT 12U

/**
 * @brief Read the implementation's minimum cache line size.
 * @return Cache-line size in bytes derived from CTR_EL0.
 */
uint32_t arm64_cache_line_size(void)
{
	uint64_t ctr;

	__asm__ __volatile__("mrs %0, ctr_el0" : "=r"(ctr));
	return 4U << (ctr & 0xfU);
}

/**
 * @brief Clean or invalidate every data-cache set and way.
 * @param[in] invalidate Non-zero to invalidate and clean lines; zero to clean.
 */
void arm64_dcache_maintain_all(uint32_t invalidate)
{
	uint64_t clidr;
	uint32_t levels;
	uint32_t level;

	__asm__ __volatile__("mrs %0, clidr_el1" : "=r"(clidr));
	levels = (uint32_t)((clidr >> 24) & 0x7U);

	for (level = 0; level < levels; level++) {
		uint32_t cache_type = (uint32_t)((clidr >> (level * 3U)) & 0x7U);
		uint64_t csselr = (uint64_t)level << 1;
		uint64_t ccsidr;
		uint32_t line_shift;
		uint32_t ways;
		uint32_t sets;
		uint32_t way_shift;
		uint32_t set;

		/* Skip absent and instruction-only cache levels. */
		if (cache_type < 2U)
			continue;

		__asm__ __volatile__("msr csselr_el1, %0" : : "r"(csselr) : "memory");
		isb();
		__asm__ __volatile__("mrs %0, ccsidr_el1" : "=r"(ccsidr));

		line_shift = (uint32_t)(ccsidr & 0x7U) + 4U;
		ways = (uint32_t)((ccsidr >> 3) & 0x3ffU) + 1U;
		sets = (uint32_t)((ccsidr >> 13) & 0x7fffU) + 1U;
		way_shift = ways > 1U ? (uint32_t)__builtin_clz(ways - 1U) : 32U;

		for (set = sets; set != 0U; set--) {
			uint32_t way;

			for (way = ways; way != 0U; way--) {
				uint64_t setway = csselr | ((uint64_t)(set - 1U) << line_shift);

				if (way > 1U)
					setway |= (uint64_t)(way - 1U) << way_shift;
				if (invalidate != 0U)
					__asm__ __volatile__("dc cisw, %0" : : "r"(setway) : "memory");
				else
					__asm__ __volatile__("dc csw, %0" : : "r"(setway) : "memory");
			}
		}
	}

	dsb();
	isb();
}

/**
 * @brief Clean or invalidate data-cache lines covering an address range.
 * @param[in] start Inclusive first byte address.
 * @param[in] end Exclusive last byte address.
 * @param[in] invalidate Non-zero to invalidate; zero to clean to PoC.
 */
void arm64_dcache_maintain_range(uint64_t start, uint64_t end, uint32_t invalidate)
{
	uint32_t line = arm64_cache_line_size();
	uint64_t address;

	if (start >= end || line == 0U)
		return;

	start &= ~((uint64_t)line - 1U);
	for (address = start; address < end; address += line) {
		if (invalidate != 0U)
			__asm__ __volatile__("dc ivac, %0" : : "r"(address) : "memory");
		else
			__asm__ __volatile__("dc cvac, %0" : : "r"(address) : "memory");
	}
	dsb();
}

/** @brief Invalidate the instruction cache and branch-predictor state. */
void arm64_icache_invalidate_all(void)
{
	__asm__ __volatile__("ic iallu" : : : "memory");
	dsb();
	isb();
}

/** @brief Enable the AArch64 data cache. */
void arm64_dcache_enable(void)
{
	arm64_dcache_maintain_all(0U);
	arm64_sctlr_set_bit(SCTLR_C_BIT);
	dsb();
	isb();
}

/** @brief Clean and disable the AArch64 data cache. */
void arm64_dcache_disable(void)
{
	arm64_dcache_maintain_all(0U);
	arm64_sctlr_clear_bit(SCTLR_C_BIT);
	dsb();
	isb();
}

/** @brief Enable the AArch64 instruction cache. */
void arm64_icache_enable(void)
{
	arm64_icache_invalidate_all();
	arm64_sctlr_set_bit(SCTLR_I_BIT);
	isb();
}

/** @brief Disable and invalidate the AArch64 instruction cache. */
void arm64_icache_disable(void)
{
	arm64_sctlr_clear_bit(SCTLR_I_BIT);
	arm64_icache_invalidate_all();
}

/** @brief Clean every data-cache line to the point of coherency. */
void flush_dcache_all(void)
{
	arm64_dcache_maintain_all(0U);
}

/** @brief Invalidate every data-cache line. */
void invalidate_dcache_all(void)
{
	arm64_dcache_maintain_all(1U);
}

/**
 * @brief Clean data-cache lines covering an address range.
 * @param[in] start Inclusive first byte address.
 * @param[in] end Exclusive last byte address.
 */
void flush_dcache_range(uint64_t start, uint64_t end)
{
	arm64_dcache_maintain_range(start, end, 0U);
}

/**
 * @brief Invalidate data-cache lines covering an address range.
 * @param[in] start Inclusive first byte address.
 * @param[in] end Exclusive last byte address.
 */
void invalidate_dcache_range(uint64_t start, uint64_t end)
{
	arm64_dcache_maintain_range(start, end, 1U);
}
