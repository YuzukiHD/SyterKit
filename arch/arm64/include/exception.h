/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file exception.h
 * @brief AArch64 exception frame layout and handler entry points.
 *
 * The vector table stores every general-purpose register together with the
 * banked exception-return state so a C handler can inspect a faulting
 * context. The frame layout is shared with start.S.
 */

#ifndef __ARM64_EXCEPTION_H__
#define __ARM64_EXCEPTION_H__

#define ARM64_EXC_SYNC	 0
#define ARM64_EXC_IRQ	 1
#define ARM64_EXC_FIQ	 2
#define ARM64_EXC_SERROR 3

#ifndef __ASSEMBLER__

#include <stdint.h>

/**
 * @struct arm64_regs_t
 * @brief Register frame saved by the AArch64 exception entry stubs.
 */
struct arm64_regs_t {
	uint64_t x[31]; /**< General-purpose registers x0 through x30. */
	uint64_t sp; /**< Stack pointer at the time of the exception. */
	uint64_t elr; /**< Exception link register. */
	uint64_t spsr; /**< Saved program status register. */
	uint64_t esr; /**< Exception syndrome register. */
	uint64_t far; /**< Fault address register. */
	uint64_t type; /**< ARM64_EXC_* exception class. */
};

/**
 * @brief Dispatch one saved exception frame to its class handler.
 * @param[in,out] regs Saved register frame.
 * @param[in] type ARM64_EXC_* exception class.
 */
void arm64_exception_dispatch(struct arm64_regs_t *regs, uint64_t type);

/**
 * @brief Handle a synchronous exception.
 * @param[in,out] regs Saved register frame.
 */
void arm64_do_sync_exception(struct arm64_regs_t *regs);

/**
 * @brief Handle an IRQ exception.
 * @param[in,out] regs Saved register frame.
 */
void arm64_do_irq(struct arm64_regs_t *regs);

/**
 * @brief Handle an FIQ exception.
 * @param[in,out] regs Saved register frame.
 */
void arm64_do_fiq(struct arm64_regs_t *regs);

/**
 * @brief Handle an SError exception.
 * @param[in,out] regs Saved register frame.
 */
void arm64_do_serror(struct arm64_regs_t *regs);

#endif /* __ASSEMBLER__ */

#endif /* __ARM64_EXCEPTION_H__ */
