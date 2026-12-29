/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file arch_boot.S
 * @brief Hand the Avaota F1 boot from the E907 over to the A27L2.
 *
 * The BROM runs on the E907 and jumps here, right behind the boot head. This
 * payload powers up the A27L2, points it at _start and puts the E907 to sleep.
 * It follows the vendor E907 boot0 and uses only RV32I, so it is assembled
 * with the A27L2 flags of the rest of the image.
 */

#include <dt-bindings/soc/sun300iw1.h>

#define E907_CSR_MXSTATUS  0x7c0
#define E907_CSR_MHCR	   0x7c1
#define E907_CSR_MEXSTATUS 0x7e1
#define E907_THEADISAEE	   (1 << 22)
#define E907_MHCR_ALL	   0x103f
#define E907_LPMD_MASK	   0xc
#define E907_LPMD_LIGHT	   0x4

#define PMU_AON_WAKEUP_CTRL (0x4a011064)
#define CCU_AON_A27L2_CLK   (0x4a010588)
#define CCU_APP_A27_MTCLK   (0x42001010)
#define CCU_APP_CLK	    (0x4200107c)
#define CCU_APP_BUS_RESET1  (0x42001094)
#define A27_CFG_WFI_MODE    (SUNXI_A27L2_CFG_BASE + 0x004)
#define A27_CFG_START_ADDR  (SUNXI_A27L2_CFG_BASE + 0x204)

#define CLK_ON		  0x80000000
#define WAKEUP_EN	  (1 << 8)
#define BUSCLKDIV_MASK	  (3 << 8)
#define BUSCLKDIV2_CFG_ON ((1 << 8) | (3 << 6))
#define RST_CFG_MSGBOX	  (3 << 27)
#define RST_CORE	  (1 << 26)

	.section .boot0_head, "ax", @progbits
	.balign 64
	.globl arch_boot
	.type arch_boot, @function
arch_boot:
	csrci mstatus, 0x8

	li t0, PMU_AON_WAKEUP_CTRL
	lw t1, 0(t0)
	ori t1, t1, WAKEUP_EN
	sw t1, 0(t0)

	/* The A27L2 leaves reset on HOSC, clk init raises it later. */
	li t1, CLK_ON
	li t0, CCU_AON_A27L2_CLK
	sw t1, 0(t0)
	/* PLMT, the time base of the A27L2. */
	li t0, CCU_APP_A27_MTCLK
	sw t1, 0(t0)

	li t0, CCU_APP_CLK
	lw t1, 0(t0)
	li t2, ~BUSCLKDIV_MASK
	and t1, t1, t2
	li t2, BUSCLKDIV2_CFG_ON
	or t1, t1, t2
	sw t1, 0(t0)

	/* Write back and switch off the E907 caches. */
	li t0, E907_THEADISAEE
	csrs E907_CSR_MXSTATUS, t0
	.word 0x0010000b		/* th.dcache.call */
	li t0, E907_MHCR_ALL
	csrc E907_CSR_MHCR, t0

	li t0, CCU_APP_BUS_RESET1
	lw t1, 0(t0)
	li t2, RST_CFG_MSGBOX
	or t1, t1, t2
	sw t1, 0(t0)

	la t1, _start
	li t0, A27_CFG_START_ADDR
	sw t1, 0(t0)
	li t2, A27_CFG_WFI_MODE
	sw zero, 0(t2)
1:	lw t2, 0(t0)
	bne t2, t1, 1b

	fence
	li t0, CCU_APP_BUS_RESET1
	lw t1, 0(t0)
	li t2, RST_CORE
	or t1, t1, t2
	sw t1, 0(t0)

	csrci E907_CSR_MEXSTATUS, E907_LPMD_MASK
	csrsi E907_CSR_MEXSTATUS, E907_LPMD_LIGHT
2:	wfi
	j 2b
	.size arch_boot, . - arch_boot
