/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file mmu.h
 * @brief AArch64 identity-mapped MMU interface.
 */
#ifndef __ARM64_MMU_H__
#define __ARM64_MMU_H__

#include <stdint.h>

#include "barrier.h"
#include "cache.h"
#include "interrupt.h"
#include "timer.h"

/**
 * @brief Enable an identity map with the detected DRAM marked cacheable.
 *
 * The page tables use 1-GiB block descriptors. All address space outside the
 * supplied DRAM window remains Device-nGnRnE memory so MMIO accesses keep
 * their ordering and non-cacheable semantics.
 *
 * @param[in] dram_base Physical base address of DRAM.
 * @param[in] dram_size DRAM size in bytes.
 */
void arm64_mmu_enable(uint64_t dram_base, uint64_t dram_size);

/**
 * @brief Disable the MMU and invalidate translation state.
 */
void arm64_mmu_disable(void);

/**
 * @brief Set one bit in the current exception level's SCTLR.
 * @param[in] bit Bit number to set.
 */
void arm64_sctlr_set_bit(uint32_t bit);

/**
 * @brief Clear one bit in the current exception level's SCTLR.
 * @param[in] bit Bit number to clear.
 */
void arm64_sctlr_clear_bit(uint32_t bit);

/**
 * @brief Read the current exception level's SCTLR.
 * @return Current SCTLR value.
 */
uint64_t arm64_sctlr_read(void);

#endif /* __ARM64_MMU_H__ */
