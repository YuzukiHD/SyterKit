/* SPDX-License-Identifier: GPL-2.0+ */

#include <stdint.h>

#define STARTUP_MAGIC 0x54494d45U

volatile uint64_t startup_bss_probe;
volatile uint64_t startup_timer_seen;
volatile uint64_t startup_el;
volatile uint64_t startup_sp;
volatile uint64_t startup_daif;
volatile uint64_t startup_sctlr;
volatile uint64_t startup_vbar;

extern char _start[];
extern char arm64_vectors[];
extern char __stack_srv_end[];

static unsigned int failures;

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
 * @brief Record whether a startup condition held.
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
 * @brief Capture startup state for the test entry point.
 *
 * The assembly @c set_timer_count wrapper passes the caller's stack pointer,
 * so the recorded value is the one installed by the firmware start code
 * rather than this function's own frame.
 *
 * @param[in] sp Stack pointer captured before the test frame was created.
 */
void arm64_test_capture(uint64_t sp)
{
	uint64_t el;
	uint64_t daif;
	uint64_t sctlr = 0;
	uint64_t vbar = 0;

	__asm__ __volatile__("mrs %0, CurrentEL" : "=r"(el));
	el = (el >> 2) & 0x3U;
	__asm__ __volatile__("mrs %0, daif" : "=r"(daif));

	if (el == 3U) {
		__asm__ __volatile__("mrs %0, sctlr_el3" : "=r"(sctlr));
		__asm__ __volatile__("mrs %0, vbar_el3" : "=r"(vbar));
	} else if (el == 2U) {
		__asm__ __volatile__("mrs %0, sctlr_el2" : "=r"(sctlr));
		__asm__ __volatile__("mrs %0, vbar_el2" : "=r"(vbar));
	} else {
		__asm__ __volatile__("mrs %0, sctlr_el1" : "=r"(sctlr));
		__asm__ __volatile__("mrs %0, vbar_el1" : "=r"(vbar));
	}

	startup_el = el;
	startup_daif = daif;
	startup_sp = sp;
	startup_sctlr = sctlr;
	startup_vbar = vbar;
	startup_timer_seen = STARTUP_MAGIC;
}

int main(void)
{
	const uint64_t sctlr_mask = (1U << 0) | (1U << 1) | (1U << 2) | (1U << 3) | (1U << 12) |
				    (1U << 25);

	semihost_write0("TEST START arm64_startup\n");
	check(startup_bss_probe == 0U, "bss-clear");
	check(startup_timer_seen == STARTUP_MAGIC, "timer-before-main");
	check(startup_el == 3U, "el3-entry");
	check((startup_sp & 0xfU) == 0U, "stack-alignment");
	check(startup_sp == (uint64_t)(uintptr_t)__stack_srv_end, "stack-top");
	check((startup_daif & 0x3c0U) == 0x3c0U, "interrupt-mask");
	check((startup_sctlr & sctlr_mask) == 0U, "mmu-cache-disable");
	check((startup_vbar & 0x7ffU) == 0U, "vbar-alignment");
	check(startup_vbar == (uint64_t)(uintptr_t)arm64_vectors, "vbar");

	if (failures == 0U)
		semihost_write0("TEST PASS arm64_startup\n");
	return (int)failures;
}
