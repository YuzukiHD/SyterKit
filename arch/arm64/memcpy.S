/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file memcpy.S
 * @brief AArch64 assembly implementation of memcpy().
 *
 * Uses paired loads and stores when both buffers share 8-byte alignment and
 * falls back to a byte loop otherwise.
 */

	.text
	.globl memcpy
	.type memcpy, %function
	.align 4
memcpy:
	mov	x3, x0
	orr	x4, x0, x1
	tst	x4, #7
	b.ne	2f

1:	cmp	x2, #16
	b.lo	3f
	ldp	x4, x5, [x1], #16
	stp	x4, x5, [x0], #16
	sub	x2, x2, #16
	b	1b

3:	cmp	x2, #8
	b.lo	2f
	ldr	x4, [x1], #8
	str	x4, [x0], #8
	sub	x2, x2, #8

2:	cbz	x2, 4f
	ldrb	w4, [x1], #1
	strb	w4, [x0], #1
	subs	x2, x2, #1
	b.ne	2b

4:	mov	x0, x3
	ret
	.size memcpy, . - memcpy
