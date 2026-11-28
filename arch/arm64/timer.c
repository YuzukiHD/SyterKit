/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file timer.c
 * @brief AArch64 architectural counter timebase and delay functions.
 *
 * The generic timer frequency is taken from CNTFRQ_EL0, with a 24-MHz
 * fallback that matches the Allwinner high-speed oscillator.
 */

#include <io.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <types.h>

#include <log.h>

#include <timer.h>

#define DEFAULT_TIMER_FREQ_HZ 24000000U

static uint32_t init_timestamp;

/**
 * @brief Read the architectural timer frequency.
 * @return Counter frequency in Hz, or the 24-MHz fallback when unset.
 */
static uint64_t timer_freq_hz(void)
{
	uint64_t freq;

	__asm__ __volatile__("mrs %0, cntfrq_el0" : "=r"(freq));
	if (freq == 0U)
		freq = DEFAULT_TIMER_FREQ_HZ;
	return freq;
}

/** @brief Record the current microsecond counter as the log epoch. */
void set_timer_count(void)
{
	init_timestamp = (uint32_t)time_us();
}

/**
 * @brief Read the 64-bit AArch64 architectural physical counter.
 * @return Monotonic counter value in hardware ticks.
 */
uint64_t get_arch_counter(void)
{
	uint64_t counter;

	__asm__ __volatile__("isb\n"
			     "mrs %0, cntpct_el0" : "=r"(counter) : : "memory");
	return counter;
}

/**
 * @brief Return elapsed time in milliseconds.
 * @return Elapsed milliseconds at the architectural timer frequency.
 */
uint32_t time_ms(void)
{
	return (uint32_t)(time_us() / 1000U);
}

/**
 * @brief Return elapsed time in microseconds.
 * @return Elapsed microseconds at the architectural timer frequency.
 */
uint64_t time_us(void)
{
	uint64_t divisor = timer_freq_hz() / 1000000U;

	if (divisor == 0U)
		divisor = 1U;
	return get_arch_counter() / divisor;
}

/**
 * @brief Busy-wait for a number of microseconds.
 * @param[in] us Delay duration in microseconds.
 */
void udelay(uint32_t us)
{
	uint64_t start;
	uint64_t ticks;

	if (us == 0U)
		return;
	start = get_arch_counter();
	ticks = ((uint64_t)us * timer_freq_hz()) / 1000000U;
	while (get_arch_counter() - start < ticks)
		;
}

/**
 * @brief Busy-wait for a number of milliseconds.
 * @param[in] ms Delay duration in milliseconds.
 */
void mdelay(uint32_t ms)
{
	udelay(ms * 1000U);
}

/**
 * @brief Busy-wait for an implementation-specific loop count.
 * @param[in] loops Number of decrement-and-branch iterations.
 */
void sdelay(uint32_t loops)
{
	if (loops == 0U)
		return;
	__asm__ __volatile__("1:\n"
			     "subs %0, %0, #1\n"
			     "b.ne 1b" : "+r"(loops) : : "cc");
}

/**
 * @brief Return the timestamp captured during timer initialization.
 * @return Initialization time in microseconds, used as the log epoch.
 */
uint32_t get_init_timestamp(void)
{
	return init_timestamp;
}
