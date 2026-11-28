/* SPDX-License-Identifier: GPL-2.0+ */

#include <stdint.h>

#include <backtrace.h>

static unsigned int failures;
static unsigned int printed_frames;
static uintptr_t last_frame;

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
 * @brief Print one 64-bit frame address through AArch64 semihosting.
 * @param[in] value Address to print.
 */
static void semihost_write_hex(uintptr_t value)
{
	static const char hex[] = "0123456789abcdef";
	char buffer[24];
	unsigned int i;

	buffer[0] = 'B';
	buffer[1] = 'T';
	buffer[2] = ' ';
	buffer[3] = '0';
	buffer[4] = 'x';
	for (i = 0; i < 16U; i++)
		buffer[5U + i] = hex[(value >> ((15U - i) * 4U)) & 0xfU];
	buffer[21] = '\n';
	buffer[22] = '\0';
	semihost_write0(buffer);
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

/** @brief Begin collecting a call trace. */
void backtrace_print_begin(void)
{
	printed_frames = 0;
	last_frame = 0;
}

/**
 * @brief Count one address produced by the unwinder.
 * @param[in] address Program-counter address of the frame.
 */
void backtrace_print_frame(uintptr_t address)
{
	printed_frames++;
	last_frame = address;
	semihost_write_hex(address);
}

/** @brief Finish collecting a call trace. */
void backtrace_print_end(void)
{
}

/**
 * @brief Innermost frame that captures the stack.
 * @return Number of frames reported by the unwinder.
 */
static __attribute__((noinline)) int backtrace_level3(void)
{
	return dump_stack();
}

/**
 * @brief Middle frame in the call chain.
 * @return Number of frames reported by the unwinder.
 */
static __attribute__((noinline)) int backtrace_level2(void)
{
	return backtrace_level3();
}

/**
 * @brief Outermost frame in the call chain.
 * @return Number of frames reported by the unwinder.
 */
static __attribute__((noinline)) int backtrace_level1(void)
{
	return backtrace_level2();
}

int main(void)
{
	int frames;

	semihost_write0("TEST START arm64_backtrace\n");
	frames = backtrace_level1();

	check(frames >= 4, "frame-count");
	check(printed_frames == (unsigned int)frames, "print-count");
	check(last_frame != 0U, "frame-address");

	if (failures == 0U)
		semihost_write0("TEST PASS arm64_backtrace\n");
	return (int)failures;
}
