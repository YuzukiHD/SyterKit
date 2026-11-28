/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file memset.S
 * @brief AArch64 assembly implementation of memset().
 *
 * Replicates the byte value across a 64-bit register and stores 16 bytes per
 * iteration. No SIMD state is required, so the routine is usable before the
 * floating-point and vector units are enabled.
 */

	.text
	.globl memset
	.type memset, %function
	.align 4
memset:
	mov	x3, x0
	and	w1, w1, #0xff
	mov	x4, #0x0101010101010101
	mul	x1, x1, x4
	tst	x0, #7
	b.ne	2f

1:	cmp	x2, #16
	b.lo	3f
	stp	x1, x1, [x0], #16
	sub	x2, x2, #16
	b	1b

3:	cmp	x2, #8
	b.lo	2f
	str	x1, [x0], #8
	sub	x2, x2, #8

2:	cbz	x2, 4f
	strb	w1, [x0], #1
	subs	x2, x2, #1
	b.ne	2b

4:	mov	x0, x3
	ret
	.size memset, . - memset
