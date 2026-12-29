/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file start.S
 * @brief Andes A27L2 firmware start-up assembly.
 */
#include <asm/trap.h>
#include <csr.h>

	.section .text.entry, "ax", @progbits
	.balign 4
	.globl _start
	.weak malloc_init_early
	.type _start, @function
_start:
	csrc mstatus, MSTATUS_MIE
	csrw mie, zero

	la sp, __stack_srv_end

	/* Direct mode: the two low bits of mtvec stay zero. */
#ifndef CONFIG_ARCH_EXCEPTION
	la a0, unhandled_exception
#else
	la a0, irq_handler
#endif
	csrw mtvec, a0
	jal clear_bss

	/* Make the unused SRAM tail available when the allocator is linked. */
	la t0, malloc_init_early
	beqz t0, 1f
	jalr ra, t0, 0
1:

	li t0, MSTATUS_FS
	csrs mstatus, t0
	fence.i

	jal set_timer_count

#if defined(CONFIG_ARCH_ICACHE) || defined(CONFIG_ARCH_DCACHE)
	jal cache_init
#endif

#ifdef CONFIG_ARCH_ICACHE
	jal icache_enable
#endif

#ifdef CONFIG_ARCH_DCACHE
	jal dcache_enable
#endif

	fence.i

	jal main

1:	wfi
	j 1b

clear_bss:
	la t0, _sbss
	la t1, _ebss
	bgeu t0, t1, 2f
1:	sw zero, 0(t0)
	addi t0, t0, 4
	bltu t0, t1, 1b
2:	ret

#ifdef CONFIG_ARCH_EXCEPTION
	.balign 64
	.globl irq_handler
	.type irq_handler, @function
irq_handler:
	SAVE_ALL
	jal riscv_handle_exception
	RESTORE_ALL
#else
	.balign 64
	.globl unhandled_exception
	.type unhandled_exception, @function
unhandled_exception:
	wfi
	j unhandled_exception
#endif
