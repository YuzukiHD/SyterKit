/* SPDX-License-Identifier: GPL-2.0+ */

#include <stdint.h>

#include <exception.h>

#define BRK_MARKER 0xfeedfacecafebeefULL

volatile uint64_t sync_hits;
volatile uint64_t sync_esr;
volatile uint64_t sync_elr;
volatile uint64_t sync_spsr;
volatile uint64_t sync_sp;
volatile uint64_t sync_x0;
volatile uint64_t sync_x30;

extern char __stack_srv_start[];
extern char __stack_srv_end[];

static unsigned int failures;

/**
 * @brief Consume diagnostic output from the shared exception helpers.
 * @param[in] level Log level, ignored.
 * @param[in] format Format string, ignored.
 */
void printk(int level, const char *format, ...)
{
	(void)level;
	(void)format;
}

/**
 * @brief Write a NUL-terminated string through AArch64 semihosting.
 * @param[in] text String to print.
 */
static void semihost_write0(const char *text)
{
	register uintptr_t x0 __asm__("x0") = 4;
	register const char *x1 __asm__("x1") = text;

	__asm__ __volatile__("hlt #0xf000" : "+r"(x0) : "r"(x1) : "memory");
}

/**
 * @brief Record whether a test condition held.
 * @param[in] condition Non-zero when the check passed.
 * @param[in] name Test name printed on failure.
 */
static void check(int condition, const char *name)
{
	if (condition)
		return;
	semihost_write0("CHECK FAIL ");
	semihost_write0(name);
	semihost_write0("\n");
	failures++;
}

/**
 * @brief Capture the BRK exception and resume after the instruction.
 * @param[in,out] regs Saved exception frame.
 */
void arm64_do_sync_exception(struct arm64_regs_t *regs)
{
	sync_hits++;
	sync_esr = regs->esr;
	sync_elr = regs->elr;
	sync_spsr = regs->spsr;
	sync_sp = regs->sp;
	sync_x0 = regs->x[0];
	sync_x30 = regs->x[30];
	/* BRK is a 4-byte instruction; skip it so main can continue. */
	regs->elr += 4U;
}

void arm64_do_irq(struct arm64_regs_t *regs)
{
	(void)regs;
}

void arm64_do_fiq(struct arm64_regs_t *regs)
{
	(void)regs;
}

void arm64_do_serror(struct arm64_regs_t *regs)
{
	(void)regs;
}

int main(void)
{
	uint64_t observed_x0;
	uint64_t brk_pc;

	semihost_write0("TEST START arm64_exception\n");
	__asm__ __volatile__("adr %0, 1f\n"
			     "mov x0, %2\n"
			     "1: brk #0x1234\n"
			     "mov %1, x0"
		: "=&r"(brk_pc), "=&r"(observed_x0)
		: "r"(BRK_MARKER)
		: "x0", "memory");

	check(sync_hits == 1U, "single-exception");
	check(((sync_esr >> 26) & 0x3fU) == 0x3cU, "brk-ec");
	check((sync_esr & 0xffffU) == 0x1234U, "brk-iss");
	check(sync_x0 == BRK_MARKER, "x0-saved");
	check(sync_x30 != 0U, "x30-saved");
	check(sync_elr == brk_pc, "elr");
	check(sync_sp >= (uint64_t)(uintptr_t)__stack_srv_start &&
		      sync_sp <= (uint64_t)(uintptr_t)__stack_srv_end,
	      "sp");
	check(observed_x0 == BRK_MARKER, "x0-restored");
	check(sync_spsr != 0U, "spsr");
	if (sync_hits != 0U)
		semihost_write0("BRK exception captured\n");

	if (failures == 0U)
		semihost_write0("TEST PASS arm64_exception\n");
	return (int)failures;
}
