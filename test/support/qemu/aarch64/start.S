/* SPDX-License-Identifier: GPL-2.0+ */

	.section .text.start, "ax", %progbits
	.globl _start
	.type _start, %function
_start:
	ldr	x0, =__stack_srv_end
	mov	sp, x0
	bl	test_boot
	mov	x0, #0
	bl	qemu_sys_exit
1:	b	1b
	.size _start, . - _start

	.globl qemu_sys_write
	.type qemu_sys_write, %function
qemu_sys_write:
	mov	x8, #64
	svc	#0
	ret
	.size qemu_sys_write, . - qemu_sys_write

	.globl qemu_sys_exit
	.type qemu_sys_exit, %function
qemu_sys_exit:
	mov	x8, #93
	svc	#0
1:	b	1b
	.size qemu_sys_exit, . - qemu_sys_exit
