/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file
 * @brief Interrupt control functions for the AArch64 architecture.
 *
 * Interrupt masking uses the DAIF exception-mask bits. The architecture has
 * no banked mode stacks, so the helpers only touch PSTATE.
 */

#ifndef __INTERRUPT_H__
#define __INTERRUPT_H__

#include <stdint.h>

/**
 * @brief Enable IRQ interrupts through the architecture-neutral alias.
 *
 * Clears the PSTATE.I mask bit with @c daifclr #2.
 */
static inline void interrupt_enable(void)
{
	__asm__ __volatile__("msr daifclr, #2" : : : "memory");
}

/**
 * @brief Disable IRQ interrupts through the architecture-neutral alias.
 *
 * Sets the PSTATE.I mask bit with @c daifset #2.
 */
static inline void interrupt_disable(void)
{
	__asm__ __volatile__("msr daifset, #2" : : : "memory");
}

/**
 * @brief Return the current DAIF mask bits.
 * @return DAIF value, with I, F, A and D in bits 7 through 9.
 */
static inline uint64_t arm64_read_daif(void)
{
	uint64_t value;

	__asm__ __volatile__("mrs %0, daif" : "=r"(value) : : "memory");
	return value;
}

/**
 * @brief Mask every asynchronous exception at the current exception level.
 */
static inline void arm64_interrupt_disable_all(void)
{
	__asm__ __volatile__("msr daifset, #0xf" : : : "memory");
}

#endif /* __INTERRUPT_H__ */
