/* SPDX-License-Identifier: GPL-2.0+ */

/*
 * Bare-metal test payload for the A27L2. It is carried as data inside the E907
 * application, copied to DRAM and started with "a27l2 test". It needs no stack
 * and assumes the E907 has already set up UART0.
 */

#include <dt-bindings/soc/sun300iw1.h>

#include "a27l2_test.h"

#define UART_THR      0x00
#define UART_LSR      0x14
#define UART_LSR_THRE 0x20

	.section .rodata.a27l2_payload, "a"
	.balign 64
	.option push
	.option norelax
	.option norvc

	.globl a27l2_payload_start
a27l2_payload_start:
	li	s0, A27L2_TEST_REPORT_ADDR
	csrr	t0, mvendorid
	sw	t0, A27L2_REPORT_MVENDORID(s0)
	csrr	t0, marchid
	sw	t0, A27L2_REPORT_MARCHID(s0)
	csrr	t0, misa
	sw	t0, A27L2_REPORT_MISA(s0)
	csrr	t0, mhartid
	sw	t0, A27L2_REPORT_MHARTID(s0)

	li	s1, SUNXI_UART0_BASE
	lla	a0, message
1:	lbu	t0, 0(a0)
	beqz	t0, 3f
2:	lw	t1, UART_LSR(s1)
	andi	t1, t1, UART_LSR_THRE
	beqz	t1, 2b
	sw	t0, UART_THR(s1)
	addi	a0, a0, 1
	j	1b

	/* The magic goes last: once the E907 sees it, the report above is complete. */
3:	fence	rw, w
	li	t0, A27L2_TEST_MAGIC
	sw	t0, A27L2_REPORT_MAGIC(s0)

	li	t0, 0
4:	addi	t0, t0, 1
	sw	t0, A27L2_REPORT_HEARTBEAT(s0)
	csrr	t1, mcycle
	sw	t1, A27L2_REPORT_MCYCLE(s0)
	j	4b

message:
	.asciz	"\r\n[A27L2] hello from the A27L2 core\r\n"
	.balign 4
	.globl a27l2_payload_end
a27l2_payload_end:
	.option pop
