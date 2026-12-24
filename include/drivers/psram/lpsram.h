/* SPDX-License-Identifier: GPL-2.0+ */

#ifndef __DRIVERS_PSRAM_LPSRAM_H__
#define __DRIVERS_PSRAM_LPSRAM_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

/**
 * @file lpsram.h
 * @brief ABI of the prebuilt sun252iw2 LPSRAM initialization library.
 *
 * The prebuilt library (soc/sun252iw2/lib/libpsram.a) takes the 0xa0-byte
 * parameter block below, updates it in place (detected part type, training
 * results and per-byte delays) and returns the initialized capacity in MiB,
 * or zero on failure.
 */

typedef struct {
	uint32_t dram_clk; /* +0x00: target clock in MHz          */
	uint32_t dram_type; /* +0x04: detected/auto-filled type     */
	uint32_t dram_zq; /* +0x08                                */
	uint32_t dram_odt_en; /* +0x0c                                */
	uint32_t dram_para1; /* +0x10: [15:0] size MB                */
	uint32_t dram_para2; /* +0x14: flags (dual die, width...)    */
	uint32_t dram_mr0; /* +0x18 (used as 16-bit MR values)     */
	uint32_t dram_mr1; /* +0x1c                                */
	uint32_t dram_mr2; /* +0x20                                */
	uint32_t dram_mr3; /* +0x24                                */
	uint32_t dram_tpr0; /* +0x28                                */
	uint32_t dram_tpr1; /* +0x2c                                */
	uint32_t dram_tpr2; /* +0x30                                */
	uint32_t dram_tpr3; /* +0x34: [7:0] SoC voltage trim        */
	uint32_t dram_tpr4; /* +0x38: UI delay training result      */
	uint32_t dram_tpr5; /* +0x3c: ZQ vref (0 -> 0x48484848)     */
	uint32_t dram_tpr6; /* +0x40: ZQ param (0 -> 72)            */
	uint32_t dram_tpr7; /* +0x44                                */
	uint32_t dram_tpr8; /* +0x48                                */
	uint32_t dram_tpr9; /* +0x4c                                */
	uint32_t dram_tpr10; /* +0x50: mode flags                    */
	uint32_t dram_tpr11; /* +0x54: RDQ window nibbles            */
	uint32_t dram_tpr12; /* +0x58: WDQ window nibbles            */
	uint32_t dram_tpr13; /* +0x5c: control flags (bit0 skips eFuse detection) */
	uint8_t rdq_delay[32]; /* +0x60: per-byte RDQ delays           */
	uint8_t wdq_delay[32]; /* +0x80: per-byte WDQ delays           */
} lpsram_para_t;

_Static_assert(sizeof(lpsram_para_t) == 0xa0U, "lpsram_para_t must match the library ABI");

/**
 * @brief Initialize the sun252iw2 LPSRAM controller.
 *
 * @param para Parameter block; updated in place with the results.
 * @return Detected PSRAM size in MiB, or zero on failure.
 */
uint32_t lpsram_init(lpsram_para_t *para);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __DRIVERS_PSRAM_LPSRAM_H__
