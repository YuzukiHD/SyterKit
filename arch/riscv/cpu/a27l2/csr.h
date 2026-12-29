/* SPDX-License-Identifier: GPL-2.0+ */

/**
 * @file csr.h
 * @brief AndeStar V5 cache control CSRs of the A27L2.
 */

#ifndef __A27L2_CSR_H__
#define __A27L2_CSR_H__

#include <csr.h>

/* Numeric names, so that no Andes aware assembler is needed. */
#define CSR_MCACHE_CTL	   0x7ca
#define CSR_MCCTLBEGINADDR 0x7cb
#define CSR_MCCTLCOMMAND   0x7cc

#define MCACHE_CTL_IC_EN (1U << 0)
#define MCACHE_CTL_DC_EN (1U << 1)

#define CCTL_L1D_VA_INVAL    0
#define CCTL_L1D_VA_WB	     1
#define CCTL_L1D_WBINVAL_ALL 6

#endif /* __A27L2_CSR_H__ */
