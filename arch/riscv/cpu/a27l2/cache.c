/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file cache.c
 * @brief L1 cache maintenance for the Andes A27L2.
 *
 * The L2 cache is left disabled, so L1 operations are enough to stay coherent
 * with DMA masters and the other cores.
 */

#include <stdint.h>

#include <cache.h>
#include <a27l2/csr.h>

/* Stepping by less than the real line size only repeats an operation. */
#define A27L2_CACHE_STEP 32U

/* The csr_*() helpers stringify their argument: expand the CSR number first. */
#define a27l2_csr_write(csr, value) csr_write(csr, value)
#define a27l2_csr_set(csr, value)   csr_set(csr, value)
#define a27l2_csr_clear(csr, value) csr_clear(csr, value)

static void cctl_range(uint64_t start, uint64_t end, uint32_t command)
{
	uintptr_t address = (uintptr_t)start & ~(uintptr_t)(A27L2_CACHE_STEP - 1U);

	for (; address < (uintptr_t)end; address += A27L2_CACHE_STEP) {
		a27l2_csr_write(CSR_MCCTLBEGINADDR, address);
		a27l2_csr_write(CSR_MCCTLCOMMAND, command);
	}
	mb();
}

void cache_init(void)
{
	/* The caches are switched on by icache_enable() and dcache_enable(). */
}

void data_sync_barrier(void)
{
	asm volatile("fence.i");
}

void icache_enable(void)
{
	a27l2_csr_set(CSR_MCACHE_CTL, MCACHE_CTL_IC_EN);
}

void dcache_enable(void)
{
	a27l2_csr_set(CSR_MCACHE_CTL, MCACHE_CTL_DC_EN);
}

void dcache_disable(void)
{
	flush_dcache_all();
	a27l2_csr_clear(CSR_MCACHE_CTL, MCACHE_CTL_DC_EN);
}

void flush_dcache_range(uint64_t start, uint64_t end)
{
	cctl_range(start, end, CCTL_L1D_VA_WB);
}

void invalidate_dcache_range(uint64_t start, uint64_t end)
{
	cctl_range(start, end, CCTL_L1D_VA_INVAL);
}

void flush_dcache_all(void)
{
	mb();
	a27l2_csr_write(CSR_MCCTLCOMMAND, CCTL_L1D_WBINVAL_ALL);
	mb();
}

/* Dropping dirty lines would lose the stack, so they are written back too. */
void invalidate_dcache_all(void)
{
	flush_dcache_all();
}
