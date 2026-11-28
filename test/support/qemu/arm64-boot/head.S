/* SPDX-License-Identifier: GPL-2.0+ */

/* Reserve the 128-byte eGON boot header so the linker places _start at the
 * same 0x80 offset used by the real A735 board image. */
	.section .boot0_head, "a", %progbits
	.space 128

	.section .text.test_capture, "ax", %progbits
	.globl set_timer_count
	.type set_timer_count, %function
set_timer_count:
	ret
	.size set_timer_count, . - set_timer_count
