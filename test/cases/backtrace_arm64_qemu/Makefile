# SPDX-License-Identifier: GPL-2.0+

TEST_TYPE := qemu-arm64-system
QEMU_SYSTEM := qemu-system-aarch64
QEMU_CPU := cortex-a57
TEST_EXTRA_CPPFLAGS := -DCONFIG_BACKTRACE=1 -DCONFIG_BACKTRACE_MIN=1
TEST_EXTRA_SOURCES := $(CURDIR)/../../../arch/arm64/backtrace.c

include ../../mk/qemu-aarch64-boot.mk
