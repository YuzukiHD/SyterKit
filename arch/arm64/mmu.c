/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file mmu.c
 * @brief AArch64 identity mapping and MMU control.
 *
 * SyterKit uses a four-level-free identity map: the low 4 GiB is described by
 * 2-MiB block descriptors so SRAM stays executable normal memory while the
 * peripheral window remains Device-nGnRnE. DRAM above 4 GiB, when present,
 * uses 1-GiB block descriptors. The page tables live in BSS, which is inside
 * the identity-mapped SRAM window.
 */

#include <stdbool.h>
#include <stdint.h>

#include "barrier.h"
#include "mmu.h"

#define MMU_L1_ENTRIES	 512U
#define MMU_L2_ENTRIES	 512U
#define MMU_LOW_GB_COUNT 4U
#define MMU_BLOCK_2M	 0x200000ULL
#define MMU_BLOCK_1G	 0x40000000ULL
#define MMU_SRAM_NORMAL	 0x200000ULL

#define MMU_ATTR_DEVICE 0U
#define MMU_ATTR_NORMAL 1U

#define MMU_DESC_VALID	 0x1ULL
#define MMU_DESC_TABLE	 0x3ULL
#define MMU_DESC_AF	 (1ULL << 10)
#define MMU_DESC_SH_INNER (2ULL << 8)
#define MMU_DESC_ATTR(x) (((uint64_t)(x) & 0x7ULL) << 2)

#define MMU_MAIR_VALUE 0x00000000000000ffULL
#define MMU_TCR_VALUE \
	(25ULL | (1ULL << 8) | (1ULL << 10) | (3ULL << 12) | (2ULL << 16))

static uint64_t l1_table[MMU_L1_ENTRIES] __attribute__((aligned(4096)));
static uint64_t l2_table[MMU_LOW_GB_COUNT][MMU_L2_ENTRIES] __attribute__((aligned(4096)));

/**
 * @brief Return the current exception level.
 * @return Exception level in the range 1 through 3.
 */
static uint32_t arm64_current_el(void)
{
	uint64_t value;

	__asm__ __volatile__("mrs %0, CurrentEL" : "=r"(value));
	return (uint32_t)((value >> 2) & 0x3U);
}

/**
 * @brief Read the current exception level's SCTLR.
 * @return Current SCTLR value.
 */
uint64_t arm64_sctlr_read(void)
{
	uint64_t value;
	uint32_t el = arm64_current_el();

	if (el == 3U)
		__asm__ __volatile__("mrs %0, sctlr_el3" : "=r"(value));
	else if (el == 2U)
		__asm__ __volatile__("mrs %0, sctlr_el2" : "=r"(value));
	else
		__asm__ __volatile__("mrs %0, sctlr_el1" : "=r"(value));
	return value;
}

/**
 * @brief Write the current exception level's SCTLR.
 * @param[in] value New SCTLR value.
 */
static void arm64_sctlr_write(uint64_t value)
{
	uint32_t el = arm64_current_el();

	if (el == 3U)
		__asm__ __volatile__("msr sctlr_el3, %0" : : "r"(value) : "memory");
	else if (el == 2U)
		__asm__ __volatile__("msr sctlr_el2, %0" : : "r"(value) : "memory");
	else
		__asm__ __volatile__("msr sctlr_el1, %0" : : "r"(value) : "memory");
	dsb();
	isb();
}

/**
 * @brief Set one bit in the current exception level's SCTLR.
 * @param[in] bit Bit number to set.
 */
void arm64_sctlr_set_bit(uint32_t bit)
{
	arm64_sctlr_write(arm64_sctlr_read() | (1ULL << bit));
}

/**
 * @brief Clear one bit in the current exception level's SCTLR.
 * @param[in] bit Bit number to clear.
 */
void arm64_sctlr_clear_bit(uint32_t bit)
{
	arm64_sctlr_write(arm64_sctlr_read() & ~(1ULL << bit));
}

/**
 * @brief Write the current exception level's translation registers.
 * @param[in] table Physical address of the level-1 table.
 */
static void arm64_install_tables(uint64_t table)
{
	uint32_t el = arm64_current_el();

	if (el == 3U) {
		__asm__ __volatile__("msr mair_el3, %0" : : "r"(MMU_MAIR_VALUE) : "memory");
		__asm__ __volatile__("msr tcr_el3, %0" : : "r"(MMU_TCR_VALUE) : "memory");
		__asm__ __volatile__("msr ttbr0_el3, %0" : : "r"(table) : "memory");
		__asm__ __volatile__("tlbi alle3" : : : "memory");
	} else if (el == 2U) {
		__asm__ __volatile__("msr mair_el2, %0" : : "r"(MMU_MAIR_VALUE) : "memory");
		__asm__ __volatile__("msr tcr_el2, %0" : : "r"(MMU_TCR_VALUE) : "memory");
		__asm__ __volatile__("msr ttbr0_el2, %0" : : "r"(table) : "memory");
		__asm__ __volatile__("tlbi alle2" : : : "memory");
	} else {
		__asm__ __volatile__("msr mair_el1, %0" : : "r"(MMU_MAIR_VALUE) : "memory");
		__asm__ __volatile__("msr tcr_el1, %0" : : "r"(MMU_TCR_VALUE) : "memory");
		__asm__ __volatile__("msr ttbr0_el1, %0" : : "r"(table) : "memory");
		__asm__ __volatile__("tlbi vmalle1" : : : "memory");
	}
	dsb();
	isb();
}

/**
 * @brief Test whether an address should use normal cacheable attributes.
 * @param[in] address Physical address to test.
 * @param[in] dram_base DRAM base address.
 * @param[in] dram_end One-past-last DRAM byte.
 * @return true for SRAM and DRAM, false for the peripheral window.
 */
static bool arm64_is_normal(uint64_t address, uint64_t dram_base, uint64_t dram_end)
{
	if (address < MMU_SRAM_NORMAL)
		return true;
	return address >= dram_base && address < dram_end;
}

/**
 * @brief Build a 2-MiB or 1-GiB block descriptor.
 * @param[in] address Block base address.
 * @param[in] normal Non-zero to use normal cacheable memory attributes.
 * @return Encoded block descriptor.
 */
static uint64_t arm64_block_desc(uint64_t address, bool normal)
{
	uint64_t desc = address | MMU_DESC_AF | MMU_DESC_VALID;

	if (normal)
		desc |= MMU_DESC_SH_INNER | MMU_DESC_ATTR(MMU_ATTR_NORMAL);
	else
		desc |= MMU_DESC_ATTR(MMU_ATTR_DEVICE);
	return desc;
}

/**
 * @brief Populate the identity map.
 * @param[in] dram_base DRAM base address.
 * @param[in] dram_size DRAM size in bytes.
 */
static void arm64_build_tables(uint64_t dram_base, uint64_t dram_size)
{
	uint64_t dram_end = dram_base + dram_size;
	uint32_t gb;
	uint32_t block;

	for (gb = 0; gb < MMU_LOW_GB_COUNT; gb++) {
		l1_table[gb] = (uint64_t)(uintptr_t)&l2_table[gb][0] | MMU_DESC_TABLE;
		for (block = 0; block < MMU_L2_ENTRIES; block++) {
			uint64_t address = (uint64_t)gb * MMU_BLOCK_1G + (uint64_t)block * MMU_BLOCK_2M;
			bool normal = arm64_is_normal(address, dram_base, dram_end);

			l2_table[gb][block] = arm64_block_desc(address, normal);
		}
	}

	for (gb = MMU_LOW_GB_COUNT; gb < MMU_L1_ENTRIES; gb++) {
		uint64_t address = (uint64_t)gb * MMU_BLOCK_1G;

		l1_table[gb] = arm64_block_desc(address, address >= dram_base && address < dram_end);
	}
}

/**
 * @brief Enable an identity map with the detected DRAM marked cacheable.
 * @param[in] dram_base Physical base address of DRAM.
 * @param[in] dram_size DRAM size in bytes.
 */
void arm64_mmu_enable(uint64_t dram_base, uint64_t dram_size)
{
	uint32_t el;

	if (dram_size != 0U && dram_base + dram_size < dram_base)
		return;

	arm64_build_tables(dram_base, dram_size);
	dsb();

	arm64_install_tables((uint64_t)(uintptr_t)l1_table);
	el = arm64_current_el();
	(void)el;

	arm64_sctlr_set_bit(0U);
	dsb();
	isb();
}

/**
 * @brief Disable the MMU and invalidate translation state.
 */
void arm64_mmu_disable(void)
{
	uint32_t el;

	arm64_sctlr_clear_bit(0U);
	dsb();

	el = arm64_current_el();
	if (el == 3U)
		__asm__ __volatile__("tlbi alle3" : : : "memory");
	else if (el == 2U)
		__asm__ __volatile__("tlbi alle2" : : : "memory");
	else
		__asm__ __volatile__("tlbi vmalle1" : : : "memory");
	dsb();
	isb();
}
