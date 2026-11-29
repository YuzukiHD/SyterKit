/* SPDX-License-Identifier: GPL-2.0+ */

#include <common.h>
#include <log.h>
#include <string.h>
#include <drivers/clk/clk.h>
#include <drivers/dram/dram.h>
#include <drivers/i2c/i2c.h>
#include <drivers/pmu/axp.h>
#include <drivers/rtc/rtc.h>
#include <drivers/serial/serial.h>
#include <dt-compatible/dram-dt.h>
#include <dt-compatible/i2c-dt.h>
#include <dt-compatible/rtc-dt.h>

int main(void)
{
	sunxi_i2c_t i2c;
	sunxi_rtc_t rtc;
	sunxi_dram_t dram;
	axp_pmu_t pmu;
	uint32_t dram_size_mb;
	uint32_t index;

	sunxi_clk_preinit();

	if (sunxi_serial_init_stdout() != 0)
		return -1;
	show_banner();

	if (sunxi_i2c_dt_read_alias(&i2c, "i2c0") != DRIVER_OK) {
		pr_err("I2C: invalid devicetree configuration\n");
		return -1;
	}
	sunxi_i2c_init(&i2c);
	if (!i2c.status) {
		pr_err("I2C: controller initialization failed\n");
		return -1;
	}
	pr_info("I2C0 ready at %u Hz\n", i2c.speed);

	if (pmu_axp8191_config(&pmu, &i2c) != DRIVER_OK || pmu_axp8191_init(&pmu) < 0) {
		pr_err("PMU: AXP8191 initialization failed\n");
		return -1;
	}
	pr_info("PMU: dcdc1 = %d mV\n", pmu_axp8191_get_vol(&pmu, "dcdc1"));

	if (sunxi_rtc_dt_read_alias(&rtc, "rtc0") == DRIVER_OK)
		pr_info("RTC: boot mode flag = 0x%08x\n", (uint32_t)rtc_get_bootmode_flag(&rtc));
	else
		pr_warn("RTC: invalid devicetree configuration\n");

	memset(&dram, 0, sizeof(dram));
	dram.power.ddr = &pmu;
	if (sunxi_dram_dt_read_alias(&dram, "dram0") != DRIVER_OK) {
		pr_err("DRAM: invalid devicetree configuration\n");
		return -1;
	}

	dram_size_mb = sunxi_dram_init(&dram);
	pr_debug("PMU DDR rails: dcdc6=%d dcdc7=%d dcdc8=%d eldo1=%d eldo2=%d mV\n",
		 pmu_axp8191_get_vol(&pmu, "dcdc6"), pmu_axp8191_get_vol(&pmu, "dcdc7"),
		 pmu_axp8191_get_vol(&pmu, "dcdc8"), pmu_axp8191_get_vol(&pmu, "eldo1"),
		 pmu_axp8191_get_vol(&pmu, "eldo2"));
	if (dram_size_mb == 0U) {
		pr_warn("DRAM: controller initialization failed\n");
	} else {
		pr_info("DRAM: %u MiB at 0x%08x\n", dram_size_mb, (uint32_t)dram.memory_base);

		volatile uint32_t *dram_mem = (volatile uint32_t *)dram.memory_base;
		for (index = 0U; index < 0x1000U; index++)
			dram_mem[index] = 0x5aa5c33cU ^ index;
		for (index = 0U; index < 0x1000U; index++) {
			if (dram_mem[index] != (0x5aa5c33cU ^ index)) {
				pr_err("DRAM: readback failed at offset 0x%08x\n",
					index * sizeof(uint32_t));
				break;
			}
		}
		if (index == 0x1000U)
			pr_info("DRAM: memory test passed\n");
	}

	pr_info("SyterKit SRAM application is running\n");
	return 0;
}
