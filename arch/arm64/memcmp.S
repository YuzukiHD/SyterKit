/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file memcmp.S
 * @brief AArch64 assembly implementation of memcmp().
 */

	.text
	.globl memcmp
	.type memcmp, %function
	.align 4
memcmp:
	cbz	x2, 2f
1:	ldrb	w3, [x0], #1
	ldrb	w4, [x1], #1
	subs	w0, w3, w4
	b.ne	3f
	subs	x2, x2, #1
	b.ne	1b
2:	mov	w0, #0
3:	ret
	.size memcmp, . - memcmp
