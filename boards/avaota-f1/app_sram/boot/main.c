/* SPDX-License-Identifier: GPL-2.0+ */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <types.h>

#include <config.h>
#include <log.h>
#include <timer.h>
#include <io.h>
#include <cache.h>

#include <common.h>
#include <mmu.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <lib/elf/elf.h>

#include <cli/cli.h>
#include <cli/cli_shell.h>
#include <cli/cli_termesc.h>

#include <image/image_loader.h>

#include <drivers/dram/dram.h>
#include <dt-compatible/dram-dt.h>
#include <drivers/gpio/gpio.h>
#include <drivers/i2c/i2c.h>
#include <drivers/clk/clk.h>
#include <drivers/clk/sun300iw1/clk.h>
#include <drivers/clk/sun300iw1/reg.h>
#include <drivers/mmc/sdcard.h>
#include <drivers/sid/sid.h>
#include <drivers/spi/spi.h>
#include <drivers/serial/serial.h>
#include <dt-compatible/mmc-dt.h>

#include "fdt_wrapper.h"
#include <lib/fatfs/ff.h>
#include <lib/fatfs/diskio.h>
#include <lib/fdt/libfdt.h>
#include "uart.h"

static sunxi_dram_t dram;

#define CONFIG_OPENSBI_FILENAME "opensbi.bin"
#define CONFIG_KERNEL_FILENAME  "Image"
#define CONFIG_DTB_FILENAME     "sunxi.dtb"
#define CONFIG_RTOS_FILENAME    "amp_rv0.bin"
#define CONFIG_CMDLINE                                                       \
	"console=ttyS0,115200 loglevel=8 root=/dev/mmcblk0p2 rootwait rw "   \
	"init=/sbin/init"

#define CONFIG_SDMMC_SPEED_TEST_SIZE 1024 // (unit: 512B sectors)

/*
 * V821 memory layout (64 MiB DRAM @ 0x80000000):
 *   0x80400000  Linux Image (RV32 text_offset = 4 MiB from DRAM base)
 *   0x80fc0000  OpenSBI fw_dynamic (0x40000 reserved by the DTS memreserve)
 *   0x81000000  E907 RTOS amp_rv0.bin ELF segments (DTS rv_ddr_reserved)
 *   0x81244000  amp_rv0.bin ELF copy left in the DTS fw-region for the
 *               Linux sunxi remoteproc driver (e907_mem_fw)
 *   0x81fd0000  fw_dynamic_info handed to OpenSBI in a2
 *   0x81fe0000  device tree blob (room for OpenSBI fixups)
 *   0x82000000  FatFs cache while loading (CONFIG_FATFS_CACHE_ADDR)
 *   0x83000000  SyterKit heap while loading (outside Image/DTB/OpenSBI/cache)
 */
#define CONFIG_OPENSBI_LOAD_ADDR (0x80fc0000)
#define CONFIG_FW_INFO_ADDR      (0x81fd0000)
#define CONFIG_DTB_LOAD_ADDR     (0x81fe0000)
#define CONFIG_KERNEL_LOAD_ADDR  (0x80400000)
#define CONFIG_RTOS_LOAD_ADDR    (0x81244000)
#define CONFIG_RTOS_LOAD_MAX     (0x200000)
#define CONFIG_HEAP_BASE         (0x83000000)
#define CONFIG_HEAP_SIZE         (8 * 1024 * 1024)

#define CONFIG_DEFAULT_BOOTDELAY 0

#define FILENAME_MAX_LEN 16
typedef struct {
	uint8_t *dest;
	uint8_t *of_dest;
	uint8_t *sbi_dest;
	char filename[FILENAME_MAX_LEN];
	char of_filename[FILENAME_MAX_LEN];
	char sbi_filename[FILENAME_MAX_LEN];
} image_info_t;

/* OpenSBI fw_dynamic_info (RV32: unsigned long is 32 bits) */
struct fw_dynamic_info {
	uint32_t magic;
	uint32_t version;
	uint32_t next_addr;
	uint32_t next_mode;
	uint32_t options;
	uint32_t boot_hart;
};

#define FW_DYNAMIC_INFO_MAGIC_VALUE 0x4942534fU
#define FW_DYNAMIC_INFO_VERSION_1   0x1U
#define FW_DYNAMIC_INFO_NEXT_MODE_S 0x1U

extern sunxi_serial_t uart_dbg;

image_info_t image;

#define CHUNK_SIZE 0x20000

static int fatfs_loadimage(char *filename, BYTE *dest)
{
	FIL file;
	UINT byte_to_read = CHUNK_SIZE;
	UINT byte_read;
	UINT total_read = 0;
	FRESULT fret;
	int ret = 1;
	uint32_t start, time;

	fret = f_open(&file, filename, FA_OPEN_EXISTING | FA_READ);
	if (fret != FR_OK) {
		pr_err("FATFS: open, filename: [%s]: error %d\n", filename, fret);
		ret = -1;
		goto open_fail;
	}

	start = time_ms();

	do {
		byte_read = 0;
		fret = f_read(&file, (void *)(dest), byte_to_read, &byte_read);
		dest += byte_read;
		total_read += byte_read;
	} while (byte_read >= byte_to_read && fret == FR_OK);

	time = time_ms() - start + 1;

	if (fret != FR_OK) {
		pr_err("FATFS: read: error %d\n", fret);
		ret = -1;
		goto read_fail;
	}
	ret = 0;

read_fail:
	fret = f_close(&file);

	uint32_t kib_per_ms = total_read / time;
	pr_info("FATFS: read in %ums at %u.%02uMB/S\n", time, kib_per_ms / 1024, (kib_per_ms % 1024) * 100 / 1024);

open_fail:
	return ret;
}

/*
 * Load the E907 RTOS image (amp_rv0.bin) into the DTS fw-region, copy its
 * ELF segments to their load addresses and start the E907 core, mirroring
 * what Allwinner's U-Boot "bootrv" does for the Linux sunxi remoteproc
 * driver:
 *   - the ELF copy stays at fw-region (0x81244000) so the kernel remoteproc
 *     driver can parse its resource table when it attaches (RPROC_DETACHED),
 *   - the E907 runs the RTOS (WiFi PHY/RPMSG service + PM) from 0x81000000.
 *
 * E907 start sequence (sun300iw1): the core reset is RST_BUS_E907 at
 * CCU_APP + 0x9c (key 0xA5690000, bit 0 released), the boot address is
 * RV_CFG_STA_ADD_REG at 0x43030204.
 */
static int load_rtos_firmware(void)
{
	uint8_t *elf = (uint8_t *)CONFIG_RTOS_LOAD_ADDR;
	Elf32_Ehdr *ehdr = (Elf32_Ehdr *)elf;
	const uint32_t ccu_app = 0x42001000;
	const uint32_t rv_cfg = 0x43030000;
	uint32_t entry;
	int i, segs = 0;

	pr_info("FATFS: read %s addr=%x\n", CONFIG_RTOS_FILENAME, CONFIG_RTOS_LOAD_ADDR);
	/* A zero tail keeps the ELF copy valid for the kernel fw-region parser. */
	memset(elf, 0, CONFIG_RTOS_LOAD_MAX);
	if (fatfs_loadimage(CONFIG_RTOS_FILENAME, elf))
		return -1;

	if (ehdr->e_ident[0] != 0x7f || ehdr->e_ident[1] != 'E' ||
	    ehdr->e_ident[2] != 'L' || ehdr->e_ident[3] != 'F') {
		pr_err("RTOS: %s is not an ELF image\n", CONFIG_RTOS_FILENAME);
		return -1;
	}

	for (i = 0; i < ehdr->e_phnum; i++) {
		Elf32_Phdr *phdr = (Elf32_Phdr *)(elf + ehdr->e_phoff + i * ehdr->e_phentsize);

		if (phdr->p_type != PT_LOAD || phdr->p_memsz == 0)
			continue;
		if (phdr->p_offset + phdr->p_filesz > CONFIG_RTOS_LOAD_MAX ||
		    phdr->p_vaddr + phdr->p_memsz > 0x81200000U) {
			pr_err("RTOS: invalid ELF segment %d\n", i);
			return -1;
		}
		memcpy((void *)phdr->p_vaddr, elf + phdr->p_offset, phdr->p_filesz);
		if (phdr->p_memsz > phdr->p_filesz)
			memset((void *)(phdr->p_vaddr + phdr->p_filesz), 0,
			       phdr->p_memsz - phdr->p_filesz);
		segs++;
	}
	if (!segs) {
		pr_err("RTOS: no loadable segments in %s\n", CONFIG_RTOS_FILENAME);
		return -1;
	}

	entry = ehdr->e_entry;
	pr_info("RTOS: amp_rv0.bin entry 0x%08x (%d segment(s)), starting E907\n", entry, segs);

	flush_dcache_range(CONFIG_RTOS_LOAD_ADDR, CONFIG_RTOS_LOAD_ADDR + CONFIG_RTOS_LOAD_MAX);
	flush_dcache_range(0x81000000, 0x81200000);

	/*
	 * Same sequence as Allwinner U-Boot's sunxi_e907_clock_reset() /
	 * sunxi_e907_clock_init() on sun300iw1:
	 *   CCU_APP + 0x80  BUS_CLK_GATING0  bit 0 = riscv_cfg gate
	 *   CCU_APP + 0x90  BUS_Reset0       bit 0 = rv_cfg_rst, bit 1 = rv_sys_apb_rst
	 *   CCU_APP + 0x9c  E907_RSTN        key 0xA5690000/0xA5690001
	 *   RV_CFG  + 0x204 E907_STA_ADD_REG boot address
	 */
	uint32_t reg;

	/* sunxi_e907_clock_reset: gate rv_cfg clock, assert resets */
	writel(readl(ccu_app + 0x80) & ~(1U << 0), ccu_app + 0x80);
	writel(readl(ccu_app + 0x90) & ~((1U << 0) | (1U << 1)), ccu_app + 0x90);
	writel(0xa5690000U, ccu_app + 0x9c);
	udelay(10);

	/* sunxi_e907_clock_init: release resets, re-gate clock, set entry, boot */
	reg = readl(ccu_app + 0x90);
	writel(reg | (1U << 0) | (1U << 1), ccu_app + 0x90);
	reg = readl(ccu_app + 0x80);
	writel(reg | (1U << 0), ccu_app + 0x80);
	writel(entry, rv_cfg + 0x204);
	writel(0xa5690001U, ccu_app + 0x9c);
	udelay(100);

	return 0;
}

static int load_sdcard(image_info_t *image)
{
	FATFS fs;
	FRESULT fret;
	int ret;
	uint32_t start;

	start = time_ms();

	fret = f_mount(&fs, "", 1);
	if (fret != FR_OK) {
		pr_err("FATFS: mount error: %d\n", fret);
		return -1;
	} else {
		pr_debug("FATFS: mount OK\n");
	}

	/* load OpenSBI */
	pr_info("FATFS: read %s addr=%x\n", image->sbi_filename, (uint32_t)image->sbi_dest);
	ret = fatfs_loadimage(image->sbi_filename, image->sbi_dest);
	if (ret)
		return ret;

	/* load DTB */
	pr_info("FATFS: read %s addr=%x\n", image->of_filename, (uint32_t)image->of_dest);
	ret = fatfs_loadimage(image->of_filename, image->of_dest);
	if (ret)
		return ret;

	/* load Kernel */
	pr_info("FATFS: read %s addr=%x\n", image->filename, (uint32_t)image->dest);
	ret = fatfs_loadimage(image->filename, image->dest);
	if (ret)
		return ret;

	/* load and start the E907 RTOS image before leaving FATFS */
	ret = load_rtos_firmware();
	if (ret)
		return ret;

	/* umount fs */
	fret = f_mount(0, "", 0);
	if (fret != FR_OK) {
		pr_err("FATFS: unmount error %d\n", fret);
		return -1;
	} else {
		pr_debug("FATFS: unmount OK\n");
	}
	pr_info("FATFS: done in %ums\n", time_ms() - start);

	return 0;
}

static int fdt_pack_reg(const void *fdt, void *buf, uint64_t address, uint64_t size)
{
	int address_cells = fdt_address_cells(fdt, 0);
	int size_cells = fdt_size_cells(fdt, 0);
	char *p = buf;

	if (address_cells == 2)
		*(fdt64_t *)p = cpu_to_fdt64(address);
	else
		*(fdt32_t *)p = cpu_to_fdt32(address);
	p += 4 * address_cells;

	if (size_cells == 2)
		*(fdt64_t *)p = cpu_to_fdt64(size);
	else
		*(fdt32_t *)p = cpu_to_fdt32(size);
	p += 4 * size_cells;

	return p - (char *)buf;
}

static char *skip_spaces(char *str)
{
	while (*str == ' ')
		str++;
	return str;
}

static int update_dtb_for_linux(uint32_t dram_size)
{
	int ret = 0;

	/* Force image.of_dest to be a pointer to fdt_header structure */
	struct fdt_header *dtb_header = (struct fdt_header *)image.of_dest;

	/* Check if DTB header is valid */
	if ((ret = fdt_check_header(dtb_header)) != 0) {
		pr_err("Invalid device tree blob: %s\n", fdt_strerror(ret));
		goto _error;
	}

	/* Get the total size of DTB */
	uint32_t size = fdt_totalsize(image.of_dest);

	pr_debug("FDT dtb size = %d\n", size);

	if ((ret = fdt_increase_size(image.of_dest, 0x2000)) != 0) {
		pr_err("FDT: device tree increase error: %s\n", fdt_strerror(ret));
		goto _error;
	}

	int memory_node = fdt_find_or_add_subnode(image.of_dest, 0, "memory");

	if ((ret = fdt_setprop_string(image.of_dest, memory_node, "device_type", "memory")) != 0) {
		pr_err("Can't change memory size node: %s\n", fdt_strerror(ret));
		goto _error;
	}

	uint8_t *tmp_buf = (uint8_t *)malloc(16 * sizeof(uint8_t));

	/* fix up memory region */
	int len = fdt_pack_reg(image.of_dest, tmp_buf, dram.memory_base, (dram_size * 1024 * 1024));

	if ((ret = fdt_setprop(image.of_dest, memory_node, "reg", tmp_buf, len)) != 0) {
		pr_err("Can't change memory base node: %s\n", fdt_strerror(ret));
		free(tmp_buf);
		goto _error;
	}

	/* Get the offset of "/chosen" node */
	int chosen_node = fdt_find_or_add_subnode(image.of_dest, 0, "chosen");

	len = 0;
	/* Replace any stale DTB bootargs with the board command line */
	char *old_bootargs = (void *)fdt_getprop(image.of_dest, chosen_node, "bootargs", &len);
	static char bootargs_buf[512];
	size_t pos = 0;
	const char *src;

	(void)old_bootargs;
	(void)skip_spaces;
	src = CONFIG_CMDLINE;
	while (*src && pos < sizeof(bootargs_buf) - 1)
		bootargs_buf[pos++] = *src++;
	bootargs_buf[pos] = '\0';

	pr_info("Kernel cmdline = [%s]\n", bootargs_buf);

_add_dts_size:
	/* Modify bootargs string */
	ret = fdt_setprop_string(image.of_dest, chosen_node, "bootargs", bootargs_buf);
	if (ret == -FDT_ERR_NOSPACE) {
		pr_debug("FDT: FDT_ERR_NOSPACE, Size = %d, Increase Size = %d\n", size, 0x2000);
		ret = fdt_increase_size(image.of_dest, 0x2000);
		if (!ret) {
			goto _add_dts_size;
		} else {
			pr_err("DTB: Can't increase blob size: %s\n", fdt_strerror(ret));
			goto _error;
		}
	} else if (ret < 0) {
		pr_err("Can't change bootargs node: %s\n", fdt_strerror(ret));
		goto _error;
	}

	/* Get the total size of DTB */
	pr_debug("Modify FDT Size = %d\n", fdt_totalsize(image.of_dest));

	if (ret < 0) {
		pr_err("libfdt fdt_setprop() error: %s\n", fdt_strerror(ret));
		goto _error;
	}

	return 0;

_error:
	return -1;
}

/* Allow S-mode (Linux) to use the Andes CCTL cache maintenance CSRs. */
static void enable_supervisor_cctl(void)
{
	uint32_t mcache = 0, mmsc = 0;

	__asm__ volatile("csrr %0, 0x7ca" : "=r"(mcache));
	__asm__ volatile("csrr %0, 0xfc2" : "=r"(mmsc));
	pr_info("A27L2: mcache_ctl=0x%08x mmsc_cfg=0x%08x\n", mcache, mmsc);
	mcache |= (1U << 8); /* MCACHE_CTL_CCTL_SUEN */
	__asm__ volatile("csrw 0x7ca, %0" : : "r"(mcache));
	__asm__ volatile("csrr %0, 0x7ca" : "=r"(mcache));
	pr_info("A27L2: mcache_ctl after CCTL_SUEN=0x%08x\n", mcache);
}

/* Match the OpenSBI sunxi_uart baud calculation: switch APB_SPEC back to HOSC
 * and reprogram the UART divider for the HOSC frequency OpenSBI expects. */
static void handoff_uart_to_opensbi(void)
{
	uint32_t st = readl(SUNXI_CCU_AON_BASE + PLL_FUNC_CFG_REG);
	uint32_t hosc = (st & PLL_FUNC_CFG_REG_DCXO_ST_CLEAR_MASK) ?
			24000000U : 40000000U;
	uint32_t reg = readl(SUNXI_CCU_AON_BASE + APB_SPEC_CLK_REG);

	pr_info("A27L2: pll_func_cfg=0x%08x hosc=%u\n", st, hosc);
	reg &= ~(APB_SPEC_CLK_REG_APB_SPEC_SEL_CLEAR_MASK |
		 APB_SPEC_CLK_REG_APB_SPEC_CLK_DIV_CLEAR_MASK);
	writel(reg, SUNXI_CCU_AON_BASE + APB_SPEC_CLK_REG);
	udelay(100);
	uart_dbg.uart_clk.parent_clk = hosc;
	uart_dbg.baud_rate = UART_BAUDRATE_115200;
	sunxi_serial_init(&uart_dbg);
}

static int abortboot_single_key(int bootdelay)
{
	int abort = 0;
	unsigned long ts;

	pr_info("Hit any key to stop autoboot: %2d ", bootdelay);

	/* Check if key already pressed */
	if (tstc()) { /* we got a key press */
		uart_getchar(); /* consume input */
		printk(LOG_LEVEL_MUTE, "\b\b\b%2d", bootdelay);
		abort = 0; /* auto boot */
	}

	while ((bootdelay > 0) && (!abort)) {
		--bootdelay;
		/* delay 1000 ms */
		ts = time_ms();
		do {
			if (tstc()) { /* we got a key press */
				abort = 1; /* don't auto boot */
				break;
			}
			udelay(10000);
		} while (!abort && time_ms() - ts < 1000);
		printk(LOG_LEVEL_MUTE, "\b\b\b%2d ", bootdelay);
	}
	uart_putchar('\n');
	return abort;
}

msh_declare_command(boot);
msh_define_help(boot, "boot to linux", "Usage: boot\n");
int cmd_boot(int argc, const char **argv)
{
	struct fw_dynamic_info *info = (struct fw_dynamic_info *)CONFIG_FW_INFO_ADDR;
	void (*opensbi_entry)(uint32_t hartid, uint32_t dtb, uint32_t fw_info);

	/* Sanity check the RISC-V Linux Image header loaded from the SD card. */
	uint8_t *img = image.dest;
	uint32_t image_magic = *(uint32_t *)(img + 0x30);
	uint32_t text_offset = *(uint32_t *)(img + 0x08);
	uint32_t image_size = *(uint32_t *)(img + 0x10);

	pr_info("Linux Image: code0=0x%08x magic=0x%08x text_offset=0x%x size=0x%x\n",
		*(uint32_t *)img, image_magic, text_offset, image_size);

	if (image_magic != 0x43534952U) {
		pr_err("boot: invalid RISC-V Linux Image magic (expected 'RISC')\n");
		return -1;
	}

	enable_supervisor_cctl();

	/*
	 * Work around the vendor sun300iw1 OpenSBI timer sanity check:
	 * after a 60 s window it enters the "awbase abnormal" hang loop.
	 * NOP the call to that handler in sbi_timer_event_start().
	 */
	{
		volatile uint32_t *p = (volatile uint32_t *)(CONFIG_OPENSBI_LOAD_ADDR + 0x21ec);
		if (*p == 0x408040efU) {
			*p = 0x00000013U;
			flush_dcache_range((uintptr_t)p, (uintptr_t)p + 4);
			__asm__ volatile("fence.i" ::: "memory");
			pr_info("boot: patched OpenSBI timer abnormal-call\n");
		} else {
			pr_info("boot: OpenSBI timer patch skipped (0x%08x)\n", *p);
		}
	}

	/* Prepare the OpenSBI fw_dynamic_info structure (version 1, S-mode). */
	info->magic = FW_DYNAMIC_INFO_MAGIC_VALUE;
	info->version = FW_DYNAMIC_INFO_VERSION_1;
	info->next_addr = (uint32_t)image.dest;
	info->next_mode = FW_DYNAMIC_INFO_NEXT_MODE_S;
	info->options = 0;
	info->boot_hart = 0;

	pr_info("boot: kernel   @ 0x%08x\n", (uint32_t)image.dest);
	pr_info("boot: dtb      @ 0x%08x\n", (uint32_t)image.of_dest);
	pr_info("boot: opensbi  @ 0x%08x\n", CONFIG_OPENSBI_LOAD_ADDR);
	pr_info("boot: fw_info  @ 0x%08x\n\n", CONFIG_FW_INFO_ADDR);

	opensbi_entry = (void (*)(uint32_t, uint32_t, uint32_t))CONFIG_OPENSBI_LOAD_ADDR;
	handoff_uart_to_opensbi();
	opensbi_entry(0, (uint32_t)image.of_dest, CONFIG_FW_INFO_ADDR);

	return 0;
}

const msh_command_entry commands[] = {
	msh_define_command(boot),
	msh_command_end,
};


/*
 * On sun300iw1 the bootloader (boot0) copies the low 256 bytes of the
 * hardware eFuse array into the DDR shadow at 0x80ffff00. Both the Linux
 * sunxi-sid driver and the V821 WiFi RTOS (PHY calibration, MAC address,
 * trims) read that shadow through the efuse_ram_reserved memory region.
 * SyterKit boots without boot0, so populate it here while still in M-mode.
 */
static void populate_efuse_shadow(void)
{
	static const sunxi_sid_t sid = {
		.base = 0x43006000U,
		.size = 0x400U,
	};
	volatile uint32_t *shadow = (volatile uint32_t *)0x80ffff00U;
	uint32_t i;
	uint32_t v[4];

	pr_info("SID: populating eFuse shadow at 0x80ffff00 from hardware\n");
	for (i = 0; i < 0x100U; i += 4)
		shadow[i / 4] = sunxi_efuse_read(&sid, i);
	for (i = 0; i < 0x100U; i += 16) {
		v[0] = shadow[(i + 0) / 4];
		v[1] = shadow[(i + 4) / 4];
		v[2] = shadow[(i + 8) / 4];
		v[3] = shadow[(i + 12) / 4];
		pr_info("SID %02x: %08x %08x %08x %08x\n", i, v[0], v[1], v[2], v[3]);
	}
	flush_dcache_range(0x80ffff00U, 0x80ffff00U + 0x100U);
}

/* 
 * main function for the bootloader. Initializes and sets up the system, loads the kernel and device tree binary from
 * an SD card, sets boot arguments, and boots the kernel. If the kernel fails to boot, the function jumps to FEL mode.
 */
int main(void)
{
	sdmmc_pdata_t boot_card = { 0 };
	sunxi_sdhci_t sdhci0;

	sunxi_clk_preinit();

	if (sunxi_serial_init_stdout() != 0)
		return -1;

	show_banner();

	/* Initialize the system clock. */

	sunxi_clk_init();

	/* Initialize the DRAM and enable memory management unit (MMU). */
	if (sunxi_dram_dt_read_alias(&dram, "dram0") != DRIVER_OK) {
		pr_err("DRAM: invalid devicetree configuration\n");
		return -1;
	}
	uint32_t dram_size = sunxi_dram_init(&dram);
	if (dram_size == 0U) {
		pr_err("DRAM: initialization failed\n");
		return -1;
	}

	/* Populate the DDR eFuse shadow used by Linux and the WiFi RTOS. */
	populate_efuse_shadow();

	/* Initialize the small memory allocator. */
	malloc_init(CONFIG_HEAP_BASE, CONFIG_HEAP_SIZE);

	/* Dump information about the system clocks. */
	sunxi_clk_dump();

	/* Clear the image_info_t struct. */
	memset(&image, 0, sizeof(image_info_t));

	/* Set the destination addresses for OpenSBI, DTB and kernel image. */
	image.sbi_dest = (uint8_t *)CONFIG_OPENSBI_LOAD_ADDR;
	image.of_dest = (uint8_t *)CONFIG_DTB_LOAD_ADDR;
	image.dest = (uint8_t *)CONFIG_KERNEL_LOAD_ADDR;

	/* Copy the filenames for OpenSBI, DTB and kernel image. */
	strcpy(image.sbi_filename, CONFIG_OPENSBI_FILENAME);
	strcpy(image.filename, CONFIG_KERNEL_FILENAME);
	strcpy(image.of_filename, CONFIG_DTB_FILENAME);

	if (sunxi_sdhci_dt_read_alias(&sdhci0, "mmc0") != DRIVER_OK) {
		pr_err("SMHC: invalid devicetree configuration\n");
		goto _shell;
	}

	/* Initialize the SD host controller. */
	if (sunxi_sdhci_init(&sdhci0) != 0) {
		pr_err("SMHC: %s controller init failed\n", sdhci0.name);
		goto _shell;
	} else {
		pr_info("SMHC: %s controller initialized\n", sdhci0.name);
	}

	/* Initialize the SD card and check if initialization is successful. */
	if (sdmmc_init(&boot_card, &sdhci0) != 0) {
		pr_warn("SMHC: init failed, retry...\n");
		if (sdmmc_init(&boot_card, &sdhci0) != 0) {
			goto _shell;
		}
	}
	disk_set_device(0, &boot_card);

	/* Load the DTB, kernel image, and configuration data from the SD card. */
	if (load_sdcard(&image) != 0) {
		pr_warn("SMHC: loading failed\n");
		goto _shell;
	}

	/* Update boot arguments based on configuration file. */
	if (update_dtb_for_linux(dram_size)) {
		goto _shell;
	}

	int bootdelay = CONFIG_DEFAULT_BOOTDELAY;

	/* Showing boot delays */
	if (abortboot_single_key(bootdelay)) {
		goto _shell;
	}

	cmd_boot(0, NULL);

_shell:
	syterkit_shell_attach(commands);

	/* Return 0 to indicate successful execution. */
	return 0;
}
