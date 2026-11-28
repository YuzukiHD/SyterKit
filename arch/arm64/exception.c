/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file exception.c
 * @brief AArch64 exception diagnostics and weak board hooks.
 *
 * The default handlers print the saved register frame, unwind the call stack
 * when backtrace support is enabled, and stop through the common abort path.
 * Boards may override any handler to add recovery or interrupt dispatch.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <types.h>

#include <exception.h>
#include <log.h>

#if defined(CONFIG_BACKTRACE)
#include <backtrace.h>
#endif

extern void abort(void);

/**
 * @brief Print one saved AArch64 exception frame.
 * @param[in] regs Saved register frame supplied by the exception entry stub.
 */
static void arm64_show_regs(const struct arm64_regs_t *regs)
{
	uint32_t i;

	for (i = 0; i + 1U < 31U; i += 2U)
		pr_err("x%02u: 0x%016lx  x%02u: 0x%016lx\n", i, (unsigned long)regs->x[i], i + 1U,
		       (unsigned long)regs->x[i + 1U]);
	pr_err("x30: 0x%016lx\n", (unsigned long)regs->x[30]);
	pr_err("sp : 0x%016lx  elr: 0x%016lx\n", (unsigned long)regs->sp, (unsigned long)regs->elr);
	pr_err("spsr: 0x%016lx  esr: 0x%016lx  far: 0x%016lx\n", (unsigned long)regs->spsr,
	       (unsigned long)regs->esr, (unsigned long)regs->far);
}

/**
 * @brief Start a backtrace from an exception frame when enabled.
 * @param[in] regs Saved register frame.
 */
static void arm64_exception_backtrace(const struct arm64_regs_t *regs)
{
#if defined(CONFIG_BACKTRACE)
	struct backtrace_context context = {
		.pc = (uintptr_t)regs->elr,
		.sp = (uintptr_t)regs->sp,
		.fp = (uintptr_t)regs->x[29],
		.lr = (uintptr_t)regs->x[30],
	};

	backtrace_from_context(&context);
#else
	(void)regs;
#endif
}

/**
 * @brief Handle a synchronous exception.
 *
 * Prints the syndrome, exception-link register and register frame, then
 * unwinds the stack before stopping.
 *
 * @param[in,out] regs Saved register frame.
 * @note Weak default hook; a board may replace it with recovery logic.
 */
void __attribute__((weak)) arm64_do_sync_exception(struct arm64_regs_t *regs)
{
	pr_err("synchronous exception: esr=0x%016lx ec=0x%02lx elr=0x%016lx far=0x%016lx\n",
	       (unsigned long)regs->esr, (unsigned long)((regs->esr >> 26) & 0x3fU),
	       (unsigned long)regs->elr, (unsigned long)regs->far);
	arm64_show_regs(regs);
	arm64_exception_backtrace(regs);
	abort();
}

/**
 * @brief Handle an IRQ exception.
 *
 * @param[in,out] regs Saved register frame.
 * @note Weak default hook for boards that provide an interrupt controller.
 */
void __attribute__((weak)) arm64_do_irq(struct arm64_regs_t *regs)
{
	pr_err("unexpected IRQ: elr=0x%016lx spsr=0x%016lx\n", (unsigned long)regs->elr,
	       (unsigned long)regs->spsr);
	arm64_show_regs(regs);
	abort();
}

/**
 * @brief Handle an FIQ exception.
 *
 * @param[in,out] regs Saved register frame.
 * @note Weak default hook for boards that provide a fast interrupt handler.
 */
void __attribute__((weak)) arm64_do_fiq(struct arm64_regs_t *regs)
{
	pr_err("unexpected FIQ: elr=0x%016lx spsr=0x%016lx\n", (unsigned long)regs->elr,
	       (unsigned long)regs->spsr);
	arm64_show_regs(regs);
	abort();
}

/**
 * @brief Handle an SError exception.
 *
 * @param[in,out] regs Saved register frame.
 * @note Weak default hook for boards that provide asynchronous abort recovery.
 */
void __attribute__((weak)) arm64_do_serror(struct arm64_regs_t *regs)
{
	pr_err("SError: esr=0x%016lx elr=0x%016lx far=0x%016lx\n", (unsigned long)regs->esr,
	       (unsigned long)regs->elr, (unsigned long)regs->far);
	arm64_show_regs(regs);
	arm64_exception_backtrace(regs);
	abort();
}

/**
 * @brief Dispatch one saved exception frame to its class handler.
 * @param[in,out] regs Saved register frame.
 * @param[in] type ARM64_EXC_* exception class.
 */
void arm64_exception_dispatch(struct arm64_regs_t *regs, uint64_t type)
{
	switch (type) {
	case ARM64_EXC_SYNC:
		arm64_do_sync_exception(regs);
		break;
	case ARM64_EXC_IRQ:
		arm64_do_irq(regs);
		break;
	case ARM64_EXC_FIQ:
		arm64_do_fiq(regs);
		break;
	case ARM64_EXC_SERROR:
		arm64_do_serror(regs);
		break;
	default:
		pr_err("unknown exception type %lu\n", (unsigned long)type);
		arm64_show_regs(regs);
		abort();
	}
}
