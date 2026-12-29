/* SPDX-License-Identifier: GPL-2.0+ */

#ifndef __A27L2_TEST_H__
#define __A27L2_TEST_H__

/* The test payload is position independent; it is run from the start of the a27l2 reserved memory. */
#define A27L2_TEST_LOAD_ADDR 0x80280000
/* Report block the payload fills in, near the end of the same 1 MiB reserved region. */
#define A27L2_TEST_REPORT_ADDR 0x8037f000
#define A27L2_TEST_MAGIC       0xa27a27a2

#define A27L2_REPORT_MAGIC     0x00
#define A27L2_REPORT_MVENDORID 0x04
#define A27L2_REPORT_MARCHID   0x08
#define A27L2_REPORT_MISA      0x0c
#define A27L2_REPORT_MHARTID   0x10
#define A27L2_REPORT_HEARTBEAT 0x14
#define A27L2_REPORT_MCYCLE    0x18

#endif /* __A27L2_TEST_H__ */
