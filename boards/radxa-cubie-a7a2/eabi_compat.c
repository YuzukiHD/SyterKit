/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file eabi_compat.c
 * @brief Minimal AArch64 runtime compatibility shims for the Radxa Cubie A7A2.
 */

/**
 * @brief Halt the system in an infinite loop.
 */
void abort(void)
{
	for (;;)
		;
}

/**
 * @brief Handle a raise signal.
 *
 * @param[in] signum Signal number, ignored by this stub.
 * @return Always 0.
 */
int raise(int signum)
{
	(void)signum;
	return 0;
}
