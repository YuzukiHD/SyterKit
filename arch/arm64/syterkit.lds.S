/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file syterkit.lds.S
 * @brief AArch64 linker script for the SyterKit firmware image.
 *
 * Lays out the SPL output sections in RAM for the AArch64 target. The eGON
 * boot header is placed at the start of the image, followed by the AArch64
 * entry code at the fixed 0x80 offset expected by the boot header branch.
 */
OUTPUT_FORMAT("elf64-littleaarch64", "elf64-littleaarch64", "elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(_start)

MEMORY
{
	ram (rwx) : ORIGIN = SPL_TEXT_BASE, LENGTH = SPL_MAX_SIZE
}

PHDRS
{
	text PT_LOAD FLAGS(5);
	data PT_LOAD FLAGS(6);
}

SECTIONS
{
	.text : {
		PROVIDE(__spl_start = .);
		KEEP(*(.boot0_head))
		. = ALIGN(128);
		KEEP(*(.text.entry))
		*(.text .text.*)
		KEEP(*(.note.gnu.build-id))
	} > ram :text

	.vectors : ALIGN(2048) { KEEP(*(.vectors)) } > ram :text
	.rodata : ALIGN(16) { *(.rodata .rodata.*) } > ram :text
	.data : ALIGN(16) { *(.data .data.*) } > ram :data

	PROVIDE(__spl_end = .);
	PROVIDE(__spl_size = __spl_end - __spl_start);
	PROVIDE(__code_start_address = SPL_TEXT_BASE);

	.bss (NOLOAD) : {
		. = ALIGN(8);
		_sbss = .;
		*(.bss .bss.* COMMON)
		. = ALIGN(8);
		_ebss = .;
	} > ram :data

	.stack (NOLOAD) : {
		. = ALIGN(16);
		__stack_srv_start = .;
		. += 0x4000;
		__stack_srv_end = .;
	} > ram :data

	. = ALIGN(8);
	_end = .;
	PROVIDE(__sram_end = ORIGIN(ram) + LENGTH(ram));
	ASSERT(_start == __spl_start + 0x80,
	       "Boot0 entry must be 0x80 bytes from the image start")
}
