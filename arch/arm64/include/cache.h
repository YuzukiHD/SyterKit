/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file cache.h
 * @brief AArch64 cache maintenance interface.
 *
 * The helpers perform set/way and by-VA operations with the required
 * DSB/ISB barriers. The architecture-neutral names used by drivers are
 * provided as wrappers over the AArch64 operations.
 */

#ifndef __ARM64_CACHE_H__
#define __ARM64_CACHE_H__

#include <stddef.h>
#include <stdint.h>

#include "barrier.h"

/** @brief Minimum cache line size assumed before CTR_EL0 is read. */
#define ARM64_CACHE_LINE_MIN 16U

/**
 * @brief Read the implementation's minimum cache line size.
 * @return Cache line size in bytes from CTR_EL0.
 */
uint32_t arm64_cache_line_size(void);

/**
 * @brief Clean or invalidate every data-cache set and way.
 * @param[in] invalidate Non-zero to discard lines; zero to clean them.
 */
void arm64_dcache_maintain_all(uint32_t invalidate);

/**
 * @brief Clean or invalidate data-cache lines covering an address range.
 * @param[in] start Inclusive first byte address.
 * @param[in] end Exclusive last byte address.
 * @param[in] invalidate Non-zero to invalidate; zero to clean to PoC.
 */
void arm64_dcache_maintain_range(uint64_t start, uint64_t end, uint32_t invalidate);

/**
 * @brief Enable the AArch64 data cache.
 */
void arm64_dcache_enable(void);

/**
 * @brief Clean and disable the AArch64 data cache.
 */
void arm64_dcache_disable(void);

/**
 * @brief Enable the AArch64 instruction cache.
 */
void arm64_icache_enable(void);

/**
 * @brief Disable and invalidate the AArch64 instruction cache.
 */
void arm64_icache_disable(void);

/**
 * @brief Invalidate the instruction cache and branch-predictor state.
 */
void arm64_icache_invalidate_all(void);

/** @brief Clean every data-cache line to the point of coherency. */
void flush_dcache_all(void);

/** @brief Invalidate every data-cache line. */
void invalidate_dcache_all(void);

/**
 * @brief Clean data-cache lines covering an address range.
 * @param[in] start Inclusive first byte address.
 * @param[in] end Exclusive last byte address.
 */
void flush_dcache_range(uint64_t start, uint64_t end);

/**
 * @brief Invalidate data-cache lines covering an address range.
 * @param[in] start Inclusive first byte address.
 * @param[in] end Exclusive last byte address.
 */
void invalidate_dcache_range(uint64_t start, uint64_t end);

/**
 * @brief Read the level-0 data-cache line size.
 * @return Cache-line size in bytes.
 */
static inline uint32_t arch_dcache_get_cacheline_size(void)
{
	return arm64_cache_line_size();
}

/**
 * @brief Clean a byte range from the data cache.
 * @param[in] start First byte address.
 * @param[in] size Number of bytes in the range.
 */
static inline void arch_dcache_clean_range(unsigned long start, size_t size)
{
	arm64_dcache_maintain_range((uint64_t)start, (uint64_t)start + size, 0U);
}

/**
 * @brief Invalidate a byte range from the data cache.
 * @param[in] start First byte address.
 * @param[in] size Number of bytes in the range.
 */
static inline void arch_dcache_inval_range(unsigned long start, size_t size)
{
	arm64_dcache_maintain_range((uint64_t)start, (uint64_t)start + size, 1U);
}

/** @brief Clean every data-cache line to the point of coherency. */
static inline void arch_flush_dcache_all(void)
{
	flush_dcache_all();
}

/** @brief Invalidate every data-cache line. */
static inline void arch_invalidate_dcache_all(void)
{
	invalidate_dcache_all();
}

/** @brief Enable the data cache through the architecture wrapper. */
static inline void dcache_enable(void)
{
	arm64_dcache_enable();
}

/** @brief Disable the data cache through the architecture wrapper. */
static inline void dcache_disable(void)
{
	arm64_dcache_disable();
}

/**
 * @brief Clean a byte range from the data cache.
 * @param[in] start First byte address.
 * @param[in] size Number of bytes in the range.
 */
static inline void dcache_clean_range(unsigned long start, size_t size)
{
	arch_dcache_clean_range(start, size);
}

/**
 * @brief Invalidate a byte range from the data cache.
 * @param[in] start First byte address.
 * @param[in] size Number of bytes in the range.
 */
static inline void dcache_inval_range(unsigned long start, size_t size)
{
	arch_dcache_inval_range(start, size);
}

/** @brief Flush every data-cache line. */
static inline void dcache_flush_all(void)
{
	flush_dcache_all();
}

/** @brief Invalidate every data-cache line. */
static inline void dcache_invalidate_all(void)
{
	invalidate_dcache_all();
}

/**
 * @brief Read the data-cache line size.
 * @return Cache-line size in bytes.
 */
static inline uint32_t dcache_get_cacheline_size(void)
{
	return arm64_cache_line_size();
}

/** @brief Ensure all preceding memory accesses are globally visible. */
static inline void data_sync_barrier(void)
{
	dsb();
}

#endif /* __ARM64_CACHE_H__ */
