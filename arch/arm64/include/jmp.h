/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file jmp.h
 * @brief AArch64 non-returning hand-off helpers for firmware stages.
 */

#ifndef _JMP_H_
#define _JMP_H_

#include <stdint.h>
#include <types.h>

/**
 * @brief Ensure the CPU is configured for coherent kernel execution.
 *
 * AArch64 has no ACTLR.SMP equivalent controlled by the payload; the
 * function is retained for source compatibility with board code.
 */
static inline void enable_kernel_smp(void)
{
}

/**
 * @brief Transfer control to a raw AArch64 entry address.
 *
 * @param[in] addr Entry address. The function does not return.
 */
static inline __attribute__((noreturn)) void syterkit_jmp(uintptr_t addr)
{
	__asm__ __volatile__("dsb sy\n"
			     "isb\n"
			     "br %0" ::"r"(addr)
			     : "memory");
	__builtin_unreachable();
}

/** @brief Return control to the SoC FEL entry point. */
static inline __attribute__((noreturn)) void jmp_to_fel(void)
{
	syterkit_jmp(0x20);
}

/**
 * @brief Enter a 64-bit Linux kernel with its device tree address.
 *
 * @param[in] addr Kernel image entry address.
 * @param[in] fdt Flattened device tree address passed in x0.
 */
static inline __attribute__((noreturn)) void syterkit_jmp_kernel(uintptr_t addr, uintptr_t fdt)
{
	register uintptr_t x0 __asm__("x0") = fdt;
	register uintptr_t x1 __asm__("x1") = 0;
	register uintptr_t x2 __asm__("x2") = 0;
	register uintptr_t x3 __asm__("x3") = 0;

	__asm__ __volatile__("br %4" : : "r"(x0), "r"(x1), "r"(x2), "r"(x3), "r"(addr) : "memory");
	__builtin_unreachable();
}

#endif // _JMP_H_
