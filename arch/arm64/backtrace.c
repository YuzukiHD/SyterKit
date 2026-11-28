/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file backtrace.c
 * @brief Frame-pointer stack unwinder for AArch64 targets.
 *
 * AArch64 keeps a linked frame-record chain in x29. Each record stores the
 * caller frame pointer followed by the caller link register, so unwinding is
 * a bounded walk over the firmware stack with code and stack range checks at
 * every step. Functions are compiled with frame pointers when backtrace
 * support is enabled.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <types.h>

#include <backtrace.h>
#include <log.h>

#define BT_LEVEL_LIMIT 64

/** @brief First byte of the loaded firmware image. */
extern uint8_t __spl_start[];
/** @brief One-past-last byte of the loaded firmware image. */
extern uint8_t __spl_end[];
/** @brief First byte of the firmware stack. */
extern uint8_t __stack_srv_start[];
/** @brief One-past-last byte of the firmware stack. */
extern uint8_t __stack_srv_end[];

/**
 * @brief Check that an address points into the loaded firmware image.
 * @param[in] address Address to validate.
 * @return true when @p address is inside the image text range.
 */
static bool backtrace_check_code(uintptr_t address)
{
	return address >= (uintptr_t)__spl_start && address < (uintptr_t)__spl_end;
}

/**
 * @brief Check that a frame record lies inside the firmware stack.
 * @param[in] address Frame-record address to validate.
 * @return true when a complete 16-byte record fits in the stack.
 */
static bool backtrace_check_frame(uintptr_t address)
{
	uintptr_t start = (uintptr_t)__stack_srv_start;
	uintptr_t end = (uintptr_t)__stack_srv_end;

	return (address & 0x7U) == 0U && address >= start && address <= end - 16U;
}

/**
 * @brief Check that a single stack word lies inside the firmware stack.
 * @param[in] address Word address to validate.
 * @return true when the complete word fits in the stack.
 */
static bool backtrace_check_stack_word(uintptr_t address)
{
	uintptr_t start = (uintptr_t)__stack_srv_start;
	uintptr_t end = (uintptr_t)__stack_srv_end;

	return address >= start && address <= end - sizeof(uint64_t);
}

/**
 * @brief Walk a frame-pointer context and print its call trace.
 * @param[in] context Saved program counter, stack pointer, frame pointer and
 *                    link register.
 * @return Number of frames printed, or zero when the context is invalid.
 */
int backtrace_from_context(const struct backtrace_context *context)
{
	uintptr_t fp;
	int frames = 0;
	int level;

	if (!context || !backtrace_check_code((uintptr_t)context->pc))
		return 0;
	fp = (uintptr_t)context->fp;
	if (!backtrace_check_frame(fp)) {
		if (!backtrace_check_stack_word((uintptr_t)context->sp))
			return 0;
		fp = (uintptr_t)context->sp;
	}
	backtrace_print_begin();
	backtrace_print_frame((uintptr_t)context->pc);
	frames = 1;

	for (level = 1; level < BT_LEVEL_LIMIT; level++) {
		uintptr_t next_fp;
		uintptr_t saved_lr;
		uintptr_t call_pc;

		if (!backtrace_check_frame(fp))
			break;
		next_fp = ((const uint64_t *)fp)[0];
		saved_lr = ((const uint64_t *)fp)[1];
		if (!backtrace_check_code(saved_lr))
			break;
		/* The saved link register points after the call instruction. */
		call_pc = saved_lr - 4U;
		if (!backtrace_check_code(call_pc))
			call_pc = saved_lr;
		backtrace_print_frame(call_pc);
		frames++;
		if (next_fp <= fp || !backtrace_check_frame(next_fp))
			break;
		fp = next_fp;
	}

	backtrace_print_end();
	return frames;
}

/**
 * @brief Walk a saved program counter and stack pointer.
 *
 * On AArch64 the second argument carries the frame-pointer value because the
 * ABI stores caller frames at x29; this keeps the common backtrace signature
 * usable from exception and board code.
 *
 * @param[in] pc Program counter at which the trace starts.
 * @param[in] sp Frame pointer for the first frame.
 * @param[in] lr Link register associated with the context.
 * @return Number of frames printed, or zero when the context is invalid.
 */
int backtrace(char *pc, long *sp, char *lr)
{
	struct backtrace_context context = {
		.pc = (uintptr_t)pc,
		.sp = (uintptr_t)sp,
		.fp = (uintptr_t)sp,
		.lr = (uintptr_t)lr,
	};

	return backtrace_from_context(&context);
}

/**
 * @brief Capture the current frame and print its call trace.
 * @return Number of frames printed, or zero when the captured context is
 *         invalid.
 */
int dump_stack(void)
{
	struct backtrace_context context;
	uintptr_t pc;
	uintptr_t fp;
	uintptr_t lr;
	uintptr_t sp;

	__asm__ __volatile__("adr %0, ." : "=r"(pc));
	__asm__ __volatile__("mov %0, x29" : "=r"(fp));
	__asm__ __volatile__("mov %0, x30" : "=r"(lr));
	__asm__ __volatile__("mov %0, sp" : "=r"(sp));

	context.pc = pc;
	context.sp = sp;
	context.fp = fp;
	context.lr = lr;
	return backtrace_from_context(&context);
}
