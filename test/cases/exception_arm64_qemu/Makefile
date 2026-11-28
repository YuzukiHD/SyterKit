# SPDX-License-Identifier: GPL-2.0+

TEST_TYPE := qemu-arm64-system
QEMU_SYSTEM := qemu-system-aarch64
QEMU_CPU := cortex-a57
TEST_EXTRA_CPPFLAGS := -DCONFIG_ARCH_EXCEPTION=1
TEST_EXTRA_SOURCES := $(CURDIR)/../../../arch/arm64/exception.c \
	$(CURDIR)/../../../arch/arm64/eabi_compat.c

include ../../mk/qemu-aarch64-boot.mk
