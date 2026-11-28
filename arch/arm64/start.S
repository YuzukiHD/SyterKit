/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file start.S
 * @brief AArch64 firmware start-up assembly.
 *
 * Masks asynchronous exceptions, selects the current exception-level system
 * registers, installs the exception vector table, disables MMU and caches,
 * sets up the stack, clears BSS, and branches to the application entry point.
 */
#include <exception.h>
#include <linkage.h>

	.section .text.entry, "ax", %progbits
	.globl _start
	.type _start, %function
_start:
	b	reset
	.size _start, . - _start

	.section .vectors, "ax", %progbits
	.align 11
	.globl arm64_vectors
	.type arm64_vectors, %object
#if defined(CONFIG_ARCH_EXCEPTION)

	/*
	 * Every vector first saves x9 into a 16-byte scratch slot and only then
	 * loads the exception class into x9. The common entry moves the saved x9
	 * into the register frame, so the interrupted context is complete.
	 */
	.macro vector_entry type
	.balign 0x80
	sub	sp, sp, #16
	str	x9, [sp]
	mov	x9, #\type
	b	arm64_exception_entry
	.endm

arm64_vectors:
	vector_entry ARM64_EXC_SYNC
	vector_entry ARM64_EXC_IRQ
	vector_entry ARM64_EXC_FIQ
	vector_entry ARM64_EXC_SERROR
	vector_entry ARM64_EXC_SYNC
	vector_entry ARM64_EXC_IRQ
	vector_entry ARM64_EXC_FIQ
	vector_entry ARM64_EXC_SERROR
	vector_entry ARM64_EXC_SYNC
	vector_entry ARM64_EXC_IRQ
	vector_entry ARM64_EXC_FIQ
	vector_entry ARM64_EXC_SERROR
	vector_entry ARM64_EXC_SYNC
	vector_entry ARM64_EXC_IRQ
	vector_entry ARM64_EXC_FIQ
	vector_entry ARM64_EXC_SERROR
#else
arm64_vectors:
	.rept 16
	b	unhandled_exception
	.balign 0x80
	.endr
#endif
	.size arm64_vectors, . - arm64_vectors

	.section .text.entry, "ax", %progbits
reset:
	/* Mask all asynchronous exceptions before touching any state. */
	msr	daifset, #0xf

	/* Select the current exception level's SCTLR. */
	mrs	x0, CurrentEL
	lsr	x0, x0, #2
	cmp	x0, #3
	b.eq	1f
	cmp	x0, #2
	b.eq	2f
	b	3f
1:	mrs	x1, sctlr_el3
	b	4f
2:	mrs	x1, sctlr_el2
	b	4f
3:	mrs	x1, sctlr_el1
4:
	/* Clear M, A, C, SA, I and EE while preserving the rest. */
	bic	x1, x1, #0x7
	bic	x1, x1, #0x8
	bic	x1, x1, #0x1000
	bic	x1, x1, #0x2000000
	cmp	x0, #3
	b.eq	5f
	cmp	x0, #2
	b.eq	6f
	msr	sctlr_el1, x1
	b	7f
5:	msr	sctlr_el3, x1
	b	7f
6:	msr	sctlr_el2, x1
7:	isb

	/* Install the vector table for the current exception level. */
	ldr	x0, =arm64_vectors
	mrs	x1, CurrentEL
	lsr	x1, x1, #2
	cmp	x1, #3
	b.eq	8f
	cmp	x1, #2
	b.eq	9f
	msr	vbar_el1, x0
	b	10f
8:	msr	vbar_el3, x0
	b	10f
9:	msr	vbar_el2, x0
10:	isb

	/* AArch64 requires the stack pointer to stay 16-byte aligned. */
	ldr	x0, =__stack_srv_end
	mov	sp, x0

	bl	clear_bss

	/* Make the unused SRAM tail available when the allocator is linked. */
	.weak	malloc_init_early
	ldr	x0, =malloc_init_early
	cbz	x0, 11f
	blr	x0
11:
	bl	set_timer_count
	bl	main

unhandled_exception:
	wfi
	b	unhandled_exception

#if defined(CONFIG_ARCH_EXCEPTION)
arm64_exception_entry:
	/* Save x0-x30. The x9 slot is replaced by the interrupted value below. */
	sub	sp, sp, #304
	stp	x0, x1, [sp, #0]
	stp	x2, x3, [sp, #16]
	stp	x4, x5, [sp, #32]
	stp	x6, x7, [sp, #48]
	stp	x8, x9, [sp, #64]
	stp	x10, x11, [sp, #80]
	stp	x12, x13, [sp, #96]
	stp	x14, x15, [sp, #112]
	stp	x16, x17, [sp, #128]
	stp	x18, x19, [sp, #144]
	stp	x20, x21, [sp, #160]
	stp	x22, x23, [sp, #176]
	stp	x24, x25, [sp, #192]
	stp	x26, x27, [sp, #208]
	stp	x28, x29, [sp, #224]
	str	x30, [sp, #240]

	/* Recover the interrupted x9 from the vector stub's scratch slot. */
	ldr	x10, [sp, #304]
	str	x10, [sp, #72]
	/* The interrupted stack pointer sits above the scratch and frame. */
	add	x10, sp, #320
	str	x10, [sp, #248]
	/* x9 still carries the exception class at this point. */
	str	x9, [sp, #288]

	mrs	x10, CurrentEL
	lsr	x10, x10, #2
	cmp	x10, #3
	b.eq	21f
	cmp	x10, #2
	b.eq	22f
	mrs	x10, elr_el1
	str	x10, [sp, #256]
	mrs	x10, spsr_el1
	str	x10, [sp, #264]
	mrs	x10, esr_el1
	str	x10, [sp, #272]
	mrs	x10, far_el1
	str	x10, [sp, #280]
	b	23f
21:	mrs	x10, elr_el3
	str	x10, [sp, #256]
	mrs	x10, spsr_el3
	str	x10, [sp, #264]
	mrs	x10, esr_el3
	str	x10, [sp, #272]
	mrs	x10, far_el3
	str	x10, [sp, #280]
	b	23f
22:	mrs	x10, elr_el2
	str	x10, [sp, #256]
	mrs	x10, spsr_el2
	str	x10, [sp, #264]
	mrs	x10, esr_el2
	str	x10, [sp, #272]
	mrs	x10, far_el2
	str	x10, [sp, #280]
23:
	mov	x0, sp
	mov	x1, x9
	bl	arm64_exception_dispatch

	/* Let handlers change the return state before restoring the context. */
	mrs	x10, CurrentEL
	lsr	x10, x10, #2
	cmp	x10, #3
	b.eq	31f
	cmp	x10, #2
	b.eq	32f
	ldr	x10, [sp, #256]
	msr	elr_el1, x10
	ldr	x10, [sp, #264]
	msr	spsr_el1, x10
	b	33f
31:	ldr	x10, [sp, #256]
	msr	elr_el3, x10
	ldr	x10, [sp, #264]
	msr	spsr_el3, x10
	b	33f
32:	ldr	x10, [sp, #256]
	msr	elr_el2, x10
	ldr	x10, [sp, #264]
	msr	spsr_el2, x10
33:
	/* Restore the interrupted context and return through ELR/SPSR. */
	ldp	x0, x1, [sp, #0]
	ldp	x2, x3, [sp, #16]
	ldp	x4, x5, [sp, #32]
	ldp	x6, x7, [sp, #48]
	ldp	x8, x9, [sp, #64]
	ldp	x10, x11, [sp, #80]
	ldp	x12, x13, [sp, #96]
	ldp	x14, x15, [sp, #112]
	ldp	x16, x17, [sp, #128]
	ldp	x18, x19, [sp, #144]
	ldp	x20, x21, [sp, #160]
	ldp	x22, x23, [sp, #176]
	ldp	x24, x25, [sp, #192]
	ldp	x26, x27, [sp, #208]
	ldp	x28, x29, [sp, #224]
	ldr	x30, [sp, #240]
	add	sp, sp, #320
	eret
#endif

clear_bss:
	ldr	x0, =_sbss
	ldr	x1, =_ebss
	mov	x2, #0
12:	cmp	x0, x1
	b.hs	13f
	str	x2, [x0], #8
	b	12b
13:	ret
