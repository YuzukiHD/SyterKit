/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file linkage.h
 * @brief AArch64 assembler linkage and symbol metadata helpers.
 *
 * The ENTRY/END macros emit the symbol metadata expected by the linker.
 */

#ifndef __ARM64_LINKAGE_H__
#define __ARM64_LINKAGE_H__

#ifdef __cplusplus
extern "C" {
#endif

#define ALIGN .balign 4
#define ALIGN_STR ".balign 4"

#define ENTRY(name)  \
	.globl name; \
	ALIGN;       \
name:

#define WEAK(name)  \
	.weak name; \
name:

#define END(name) .size name, .- name

#define ENDPROC(name)          \
	.type name, %function; \
	END(name)

#ifdef __cplusplus
}
#endif

#endif /* __ARM64_LINKAGE_H__ */
