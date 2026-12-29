# SPDX-License-Identifier: GPL-2.0+

obj-$(CONFIG_APP_SRAM) += start.o
obj-$(CONFIG_APP_DRAM) += start.o
obj-y += cache.o timer.o

KBUILD_CFLAGS += -march=rv32imafc_zicsr_zifencei -mabi=ilp32 \
	-mcmodel=medlow -mstrict-align \
	$(call unquote,$(CONFIG_ARCH_EXTRA_CFLAG))
KBUILD_AFLAGS += -march=rv32imafc_zicsr_zifencei -mabi=ilp32 \
	-mcmodel=medlow -mstrict-align \
	$(call unquote,$(CONFIG_ARCH_EXTRA_CFLAG))
KBUILD_LDFLAGS += -m elf32lriscv
