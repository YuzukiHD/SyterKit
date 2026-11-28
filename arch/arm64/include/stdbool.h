/**
 * @file stdbool.h
 * @brief Boolean type and constants for the freestanding AArch64 C runtime.
 */
#ifndef __STDBOOL_H__
#define __STDBOOL_H__

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
/* C23 provides bool, true and false as keywords. */
#else
#include <stdint.h>

enum {
	false = 0,
	true = 1,
};

typedef int8_t bool;
#endif

#ifdef __cplusplus
}
#endif

#endif // __STDBOOL_H__
