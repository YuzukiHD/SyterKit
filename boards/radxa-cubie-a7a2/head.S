/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file head.S
 * @brief Boot0 file header for the Radxa Cubie A7A2 (sun60iw3, A735).
 *
 * The A735 Boot ROM enters the image in AArch64, so the first word is a
 * branch over the full 128-byte eGON header. The public 48-byte prefix uses
 * the layout expected by the Boot ROM and tools/mksunxi; the extended tail
 * matches the vendor boot0 header.
 */
	.section .boot0_head, "a", %progbits
	.globl boot_head
	.align 3
boot_head:
	.word	0x14000020		/* b	.+0x80 (skip the 128-byte head) */
	.ascii	"eGON.BT0"
	.word	0x12345678		/* checksum stamp, replaced by mksunxi */
	.word	0			/* image length, replaced by mksunxi */
	.word	48			/* public head size */
	.ascii	"3000"			/* public head version */
	.word	__code_start_address	/* ret_addr */
	.word	__code_start_address	/* run_addr */
	.word	0			/* boot_cpu */
	.byte	0, 0, 0, 0, '4', '.', '0', 0
	.word	0x324c5053		/* boot0 version, "SPL2" */
	.word	0			/* dtb_offset */
	.word	0			/* multi_board_dtb_offset */
	.space	68
