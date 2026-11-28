# SPDX-License-Identifier: GPL-2.0+

CROSS_COMPILE ?= aarch64-linux-gnu-

KBUILD_CFLAGS += -std=gnu11 -march=armv8-a -mgeneral-regs-only -mstrict-align \
	-mno-outline-atomics -fno-pic -fno-pie \
	-fno-tree-loop-distribute-patterns
KBUILD_AFLAGS += -march=armv8-a -mstrict-align -fno-pic -fno-pie
# Distro GCC defaults to PIE; bare-metal images must stay static and fixed.
KBUILD_IMAGE_LDFLAGS += -static -no-pie

ifeq ($(CONFIG_BACKTRACE),y)
KBUILD_CFLAGS += -fno-omit-frame-pointer -fno-optimize-sibling-calls
endif
