/* SPDX-License-Identifier: GPL-2.0+ */
#define pr_fmt(fmt) "dram-sun60iw3: " fmt

/**
 * @file dram-sun60iw3.c
 * @brief DRAM controller driver for the Allwinner sun60iw3 SoC.
 *
 * Wraps the vendor DRAM initialization library and supplies the platform
 * hooks it expects: PMU voltage control, platform validation, and logging.
 */

#include <format.h>
#include <io.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <types.h>

#include <log.h>

#include <dt2c/driver.h>
#include <drivers/dram/dram.h>
#include <drivers/pmu/axp.h>

static axp_pmu_t *dram_ddr_pmu;

extern int init_DRAM(int type, void *buff);

/*
 * The vendor library references both LPDDR4 and LPDDR5 PHY loaders even
 * though only one type is selected at runtime.  Each split archive carries
 * one type; the weak stubs satisfy the references to the other type.
 */
int __attribute__((weak)) lpddr4_phyinit_D_loadIMEM(void)
{
	return -1;
}

int __attribute__((weak)) lpddr4_phyinit_F_loadDMEM(void)
{
	return -1;
}

int __attribute__((weak)) lpddr5_phyinit_D_loadIMEM(void)
{
	return -1;
}

int __attribute__((weak)) lpddr5_phyinit_F_loadDMEM(void)
{
	return -1;
}

/**
 * @struct log_buffer
 * @brief Fixed-size buffer used to format DRAM library messages.
 */
struct log_buffer {
	char data[256];
	size_t length;
};

/**
 * @brief Append one formatted character to a log buffer.
 *
 * @param arg   Pointer to the log buffer.
 * @param value Character to append.
 */
static void log_buffer_putc(void *arg, char value)
{
	struct log_buffer *buffer = arg;

	if (buffer->length + 1U < sizeof(buffer->data))
		buffer->data[buffer->length++] = value;
}

/**
 * @brief Format a DRAM library log message through the SyterKit logger.
 *
 * @param flag Library log flag, kept for source compatibility.
 * @param fmt  printf-style format string.
 * @return 0.
 */
int log(uint32_t flag, const char *fmt, ...)
{
	struct log_buffer buffer = { 0 };
	va_list args;

	(void)flag;
	va_start(args, fmt);
	vformat(log_buffer_putc, &buffer, fmt, args);
	va_end(args);
	buffer.data[buffer.length] = '\0';
	pr_info("%s", buffer.data);
	return 0;
}

/**
 * @brief Validate the platform before the DRAM library enables training.
 *
 * The vendor library expects this hook to return the platform validation
 * magic after its controller initialization step; SyterKit has no separate
 * platform firmware to validate.
 *
 * @return The magic value expected by the DRAM library.
 */
int sunxi_platform_lib_init(void)
{
	return 0x1337;
}

/**
 * @brief Set the voltage of a named DDR supply rail.
 *
 * The DRAM library requests the DDR rails by name through this hook.  The
 * board supplies the AXP8191 PMU handle through sunxi_dram_t.power.ddr.
 *
 * @param reg_name PMU rail name.
 * @param set_vol  Target voltage in millivolts.
 * @param on       Non-zero to enable the rail.
 * @return 0 on success, -1 when no PMU is configured or the rail is unknown.
 */
int chip_set_ddr_voltage_ext(char *reg_name, int set_vol, int on)
{
	if (reg_name == NULL || dram_ddr_pmu == NULL)
		return -1;

	pr_debug("DDR rail %s = %d mV, on = %d\n", reg_name, set_vol, on);
	return pmu_axp8191_set_vol(dram_ddr_pmu, reg_name, set_vol, on);
}

/**
 * @brief Initialize the DRAM controller.
 *
 * Saves the board-provided PMU handle and delegates to the vendor init_DRAM
 * routine.
 *
 * @param dram DRAM configuration block.
 * @return Detected DRAM size in MiB, or 0 on failure.
 */
uint32_t sunxi_dram_init(sunxi_dram_t *dram)
{
	if (dram == NULL || dram->parameter_count == 0U)
		return 0U;

	dram_ddr_pmu = dram->power.ddr;
	dram->size = (uint32_t)init_DRAM(0, dram->parameters);
	return dram->size;
}

DT2C_DRIVER_COMPAT("allwinner,sunxi-dram");
