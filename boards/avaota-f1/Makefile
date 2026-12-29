# SPDX-License-Identifier: GPL-2.0+
include $(srctree)/boards/Makefile.common
apps-sram-y := app boot
apps-dram-y := hello_world
# starting the A27L2 is a job for the E907
app-$(CONFIG_ARCH_CPU_E907) := a27l2.o a27l2_payload.o
obj-$(CONFIG_ARCH_BOOT) += arch_boot.o
