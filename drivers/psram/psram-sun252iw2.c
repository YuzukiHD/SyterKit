/* SPDX-License-Identifier: GPL-2.0+ */
#define pr_fmt(fmt) "psram-sun252iw2: " fmt

/**
 * @file psram-sun252iw2.c
 * @brief Sunxi PSRAM framework glue for the sun252iw2 SoC.
 *
 * The LPSRAM initialization itself is the prebuilt library
 * (soc/sun252iw2/lib/libpsram.a); this file only adapts it to the Sunxi PSRAM
 * driver interface.
 */

#include <stddef.h>
#include <stdint.h>

#include <dt2c/driver.h>
#include <drivers/psram/lpsram.h>
#include <drivers/psram/psram.h>

_Static_assert(sizeof(lpsram_para_t) <= sizeof(((sunxi_psram_t *)0)->parameters),
	       "sunxi_psram_t parameter block is smaller than lpsram_para_t");

/**
 * @brief Initialize the PSRAM controller and memory.
 *
 * Runs the prebuilt LPSRAM library with the parameters supplied in the
 * descriptor and records the reported memory size.
 *
 * @param[in,out] psram PSRAM descriptor carrying the parameter table.
 * @return The initialized PSRAM size in megabytes, or zero on failure.
 */
uint32_t sunxi_psram_init(sunxi_psram_t *psram)
{
	if (psram == NULL || psram->parameter_count == 0U)
		return 0U;
	psram->size = lpsram_init((lpsram_para_t *)psram->parameters);
	psram->memory_size = (size_t)psram->size << 20;
	return psram->size;
}

DT2C_DRIVER_COMPAT("allwinner,sunxi-psram");
