# SPDX-License-Identifier: GPL-2.0+

TEST_ROOT := $(abspath $(CURDIR)/../..)
srctree := $(abspath $(TEST_ROOT)/..)
CASE_NAME := $(notdir $(CURDIR))
TEST_OUT ?= $(TEST_ROOT)/out
BUILD_DIR := $(TEST_OUT)/$(CASE_NAME)
TEST_ELF := $(BUILD_DIR)/$(CASE_NAME).elf
TEST_LOG := $(BUILD_DIR)/actual.txt
AARCH64_CROSS_COMPILE ?= aarch64-linux-gnu-
CC := $(AARCH64_CROSS_COMPILE)gcc
NM := $(AARCH64_CROSS_COMPILE)nm
ADDR2LINE := $(AARCH64_CROSS_COMPILE)addr2line
QEMU_AARCH64 ?= qemu-aarch64
QEMU_TIMEOUT ?= 10

TEST_OPT ?= -O0
TEST_EXTRA_CPPFLAGS ?=
TEST_EXTRA_CFLAGS ?=
TEST_EXTRA_SOURCES ?=
TEST_CPPFLAGS := -I$(srctree)/arch/arm64/include -I$(TEST_ROOT)/include \
	-I$(srctree)/include -DCONFIG_ARCH_ARM64=1 $(TEST_EXTRA_CPPFLAGS)
TEST_CFLAGS := -std=gnu11 $(TEST_OPT) -g -Wall -Wextra -Werror -ffreestanding \
	-fno-builtin -fno-common -fno-stack-protector -fno-omit-frame-pointer \
	-fno-optimize-sibling-calls -ffunction-sections -fdata-sections \
	-march=armv8-a -mgeneral-regs-only -mstrict-align -mno-outline-atomics \
	$(TEST_EXTRA_CFLAGS)
TEST_AFLAGS := $(TEST_CFLAGS)
TEST_LDFLAGS := -nostdlib -nostartfiles -static -no-pie -Wl,--gc-sections \
	-Wl,--build-id=none -Wl,-z,noexecstack -Wl,-T,$(CURDIR)/linker.ld
all_sources := $(TEST_ROOT)/support/qemu/aarch64/start.S \
	$(TEST_ROOT)/support/qemu/aarch64/runtime.c $(CURDIR)/main.c \
	$(TEST_EXTRA_SOURCES)

.PHONY: all run clean

all: $(TEST_ELF)

$(TEST_ELF): $(all_sources) $(CURDIR)/linker.ld
	@mkdir -p $(BUILD_DIR)
	@echo "  AARCH64 test/$(CASE_NAME)"
	@$(CC) $(TEST_CPPFLAGS) $(TEST_CFLAGS) $(all_sources) \
		$(TEST_LDFLAGS) -lgcc -o $@

run: $(TEST_ELF)
	@command -v $(QEMU_AARCH64) >/dev/null || { \
		echo "test: $(QEMU_AARCH64) is required" >&2; exit 1; }
	@echo "  QEMU    $(CASE_NAME)"
	@set +e; timeout $(QEMU_TIMEOUT) $(QEMU_AARCH64) -cpu cortex-a57 \
		$(TEST_ELF) >$(TEST_LOG) 2>&1; status=$$?; \
	set -e; if [ $$status -ne 0 ]; then cat $(TEST_LOG); exit $$status; fi
	@$(CURDIR)/verify.sh $(CURDIR)/data $(TEST_LOG) $(TEST_ELF) \
		$(NM) $(ADDR2LINE) || { \
		echo "--- captured QEMU output ---"; cat $(TEST_LOG); exit 1; }
	@cat $(TEST_LOG)

clean:
	@$(RM) -r $(BUILD_DIR)
