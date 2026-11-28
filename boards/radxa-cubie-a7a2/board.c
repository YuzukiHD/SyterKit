/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file board.c
 * @brief Board support for the Radxa Cubie A7A2 (sun60iw3, A735).
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <types.h>
#include <io.h>

#include <log.h>

#include <common.h>

#include <dt-bindings/soc/sun60iw3.h>

#include <mmu.h>

#include <drivers/sid/sid.h>
#include <dt-compatible/sid-dt.h>

/**
 * @brief Perform common board initialization.
 *
 * The Boot ROM leaves the A735 power rails and GPIO power modes in the state
 * required by the early firmware, so this board needs no additional setup
 * before an application starts.
 */
void board_common_init(void)
{
}

/**
 * @brief Disable the MMU, caches, and interrupts before OS handoff.
 */
void clean_syterkit_data(void)
{
	/* Disable MMU, caches, and interrupts. */
	arm64_mmu_disable();
	pr_info("disable mmu ok...\n");
	arm64_dcache_disable();
	pr_info("disable dcache ok...\n");
	arm64_icache_disable();
	pr_info("disable icache ok...\n");
	interrupt_disable();
	pr_info("free interrupt ok...\n");
}

/**
 * @brief Print the SoC identification banner for the Radxa Cubie A7A2 board.
 *
 * Reads the 128-bit chip SID from the eFuses through the devicetree SID
 * alias and prints the board model, CPU cores, and chip SID.
 */
void show_chip(void)
{
	sunxi_sid_t sid;
	uint32_t chip_sid[4];

	if (sunxi_sid_dt_read_alias(&sid, "sid0") != DRIVER_OK) {
		pr_err("SID: invalid devicetree configuration\n");
		return;
	}
	chip_sid[0] = sunxi_efuse_sram_read(&sid, 0x0U);
	chip_sid[1] = sunxi_efuse_sram_read(&sid, 0x4U);
	chip_sid[2] = sunxi_efuse_sram_read(&sid, 0x8U);
	chip_sid[3] = sunxi_efuse_sram_read(&sid, 0xcU);

	pr_info("Model: Radxa Cubie A7A2 board.\n");
	pr_info("Core: Arm Dual-Core Cortex-A76 + Arm Hexa-Core Cortex-A55\n");
	pr_info("Chip SID = %08x%08x%08x%08x\n", chip_sid[0], chip_sid[1], chip_sid[2], chip_sid[3]);
	pr_info("Chip type = A735\n");
}

/**
 * @brief Reset the system using the watchdog.
 *
 * Programs the watchdog with the reset key and then spins forever while the
 * SoC performs the reset.
 */
void sys_reset(void)
{
	write32(SUNXI_WDT0_BASE + 0x08, 0x16aa0001U);

	for (;;) {
	}
}
