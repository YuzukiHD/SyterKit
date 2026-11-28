# SPDX-License-Identifier: GPL-2.0+

TEST_ROOT := $(abspath $(CURDIR)/../..)
srctree := $(abspath $(TEST_ROOT)/..)
CASE_NAME := $(notdir $(CURDIR))
TEST_OUT ?= $(TEST_ROOT)/out
BUILD_DIR := $(TEST_OUT)/$(CASE_NAME)
TEST_ELF := $(BUILD_DIR)/$(CASE_NAME).elf
TEST_LDS := $(BUILD_DIR)/syterkit.lds
TEST_LOG := $(BUILD_DIR)/actual.txt
AARCH64_CROSS_COMPILE ?= aarch64-linux-gnu-
CC := $(AARCH64_CROSS_COMPILE)gcc
NM := $(AARCH64_CROSS_COMPILE)nm
OBJDUMP := $(AARCH64_CROSS_COMPILE)objdump
QEMU_TIMEOUT ?= 2
QEMU_MACHINE ?= virt
QEMU_CPU ?= cortex-a57
TEST_LOAD_ADDRESS := 0x40000000

TEST_CPPFLAGS := -I$(srctree)/arch/arm64/include -I$(srctree)/include \
	-DCONFIG_ARCH_ARM64=1 $(TEST_EXTRA_CPPFLAGS)
TEST_CFLAGS := -std=gnu11 -O2 -g -Wall -Wextra -Werror -ffreestanding \
	-fno-builtin -fno-common -fno-stack-protector -ffunction-sections \
	-fdata-sections -fno-omit-frame-pointer -fno-optimize-sibling-calls \
	-march=armv8-a -mgeneral-regs-only -mstrict-align \
	-mno-outline-atomics $(TEST_ARCH_FLAGS)
TEST_AFLAGS := $(TEST_CFLAGS)
TEST_LDFLAGS := -nostdlib -nostartfiles -static -no-pie \
	-Wl,--gc-sections \
	-Wl,--build-id=none -Wl,-z,noexecstack -Wl,-e,_start \
	-Wl,-T,$(TEST_LDS)
TEST_SOURCES := $(TEST_ROOT)/support/qemu/arm64-boot/head.S \
	$(srctree)/arch/arm64/start.S $(CURDIR)/main.c \
	$(TEST_EXTRA_SOURCES)

.PHONY: all run clean

all: $(TEST_ELF)

$(TEST_LDS): $(srctree)/arch/arm64/syterkit.lds.S
	@mkdir -p $(BUILD_DIR)
	@$(CC) $(TEST_CPPFLAGS) -DSPL_TEXT_BASE=$(TEST_LOAD_ADDRESS) \
		-DSPL_MAX_SIZE=0x01000000 -E -P -x assembler-with-cpp \
		$< -o $@

$(TEST_ELF): $(TEST_SOURCES) $(TEST_LDS)
	@mkdir -p $(BUILD_DIR)
	@echo "  AARCH64 test/$(CASE_NAME)"
	@$(CC) $(TEST_CPPFLAGS) $(TEST_CFLAGS) $(TEST_SOURCES) \
		$(TEST_LDFLAGS) -lgcc -o $@

run: $(TEST_ELF)
	@command -v $(QEMU_SYSTEM) >/dev/null || { \
		echo "test: $(QEMU_SYSTEM) is required" >&2; exit 1; }
	@echo "  QEMU    $(CASE_NAME)"
	@set +e; timeout $(QEMU_TIMEOUT) $(QEMU_SYSTEM) \
		-M $(QEMU_MACHINE),secure=on -cpu $(QEMU_CPU) \
		-kernel $(TEST_ELF) -nographic -monitor none -serial none \
		-nic none -no-reboot \
		-semihosting-config enable=on,target=native \
		>$(TEST_LOG) 2>&1; status=$$?; \
	set -e; if [ $$status -ne 124 ]; then \
		cat $(TEST_LOG); \
		echo "test: expected QEMU to remain in the post-main WFI loop" >&2; \
		exit 1; \
	fi
	@$(CURDIR)/verify.sh $(TEST_LOG) $(TEST_ELF) $(NM) $(OBJDUMP) || { \
		echo "--- captured QEMU output ---"; cat $(TEST_LOG); exit 1; }
	@sed '/qemu-system-.*terminating on signal/d' $(TEST_LOG)

clean:
	@$(RM) -r $(BUILD_DIR)
