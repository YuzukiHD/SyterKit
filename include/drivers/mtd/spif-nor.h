/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file spif-nor.h
 * @brief SPI NOR flash access layer for the SPIF controller.
 *
 * Provides a thin SPI NOR flash abstraction bound to the Sunxi SPIF
 * controller, covering detection, block reads and raw address reads.
 */

#ifndef __DRIVERS_MTD_SPIF_NOR_H__
#define __DRIVERS_MTD_SPIF_NOR_H__

#include <drivers/mtd/spi-nor.h>
#include <drivers/spif/spif.h>

/**
 * @struct spif_nor_t
 * @brief SPI NOR flash instance bound to a SPIF controller.
 */
typedef struct {
	int dt_node; /**< Device-tree node describing the SPI NOR flash. */
	uint8_t chip_select; /**< SPI chip-select line used by the flash. */
	uint32_t max_frequency; /**< Maximum supported SPI clock frequency, in Hz. */
	uint32_t current_frequency; /**< Currently configured SPI clock frequency, in Hz. */
	sunxi_spif_t *spif; /**< Underlying SPIF controller instance. */
	spi_nor_info_t info; /**< Detected SPI NOR flash device information. */
	/**
	 * Flash offset of the parameter area (a 64 KiB block, 64 KiB aligned), 0 for none. The sampling
	 * training works in this area, never at the start of the flash, and its result is saved here:
	 * the next start reads it at low speed and skips the training.
	 */
	uint32_t params_offset;
	/**
	 * Non-zero: spif_nor_detect() clears the block-protect bits of the status register when
	 * they are set, before anything is written (the sampling training erases and programs).
	 * The bits are non-volatile, so this changes the flash permanently. Set it before the call.
	 */
	uint8_t clear_block_protect;
	/**
	 * Non-zero: the sampling training never erases or programs. It takes the data already at
	 * @p params_offset (offset 0 for none), read at low speed, as the reference. That data must
	 * not be blank; otherwise the flash is left at the low speed. Set it before the detect call.
	 */
	uint8_t read_only_training;
} spif_nor_t;

/**
 * @brief Detect and initialize the SPI NOR flash attached to a SPIF controller.
 *
 * @param[in,out] nor SPI NOR flash instance to populate.
 *
 * @return 0 on success, or DRIVER_ERROR_INVALID if no supported flash is found.
 */
int spif_nor_detect(spif_nor_t *nor);

/**
 * @brief Read one or more contiguous blocks from the SPI NOR flash.
 */
uint32_t spif_nor_read_block(spif_nor_t *nor, uint8_t *buf, uint32_t blk_no, uint32_t blk_cnt);

/**
 * @brief Read raw bytes from the SPI NOR flash starting at a given address.
 */
uint32_t spif_nor_read(spif_nor_t *nor, uint8_t *buf, uint32_t addr, uint32_t rxlen);

/** Map the flash from @p offset into the XIP window (SUNXI_SPIF_XIP_BASE), with the detected read command. */
int spif_nor_xip_enable(spif_nor_t *nor, uint32_t offset, uint32_t len);
/** Remove the XIP mapping. */
int spif_nor_xip_disable(spif_nor_t *nor);

/**
 * @brief Program data to the SPIF NOR flash memory.
 *
 * Data is split at the flash page boundary. The destination must have been
 * erased by the caller when changing programmed bits from zero back to one.
 *
 * @return Number of bytes programmed, or 0 on invalid input or failure.
 */
uint32_t spif_nor_write(spif_nor_t *nor, const uint8_t *buf, uint32_t addr, uint32_t txlen);

/**
 * @brief Erase a range of the SPIF NOR flash.
 *
 * @p addr and @p len must be multiples of the erase block the driver uses (64 KiB when the chip has it, else 32 KiB or
 * 4 KiB). A write protected flash ignores the command without an error (see spif_nor_t::clear_block_protect).
 *
 * @return 0 on success, or a negative driver error code.
 */
int spif_nor_erase(spif_nor_t *nor, uint32_t addr, uint32_t len);

#endif /* __DRIVERS_MTD_SPIF_NOR_H__ */
