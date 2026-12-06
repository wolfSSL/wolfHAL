# board.mk
#
# Copyright (C) 2026 wolfSSL Inc.
#
# This file is part of wolfHAL.
#
# wolfHAL is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 3 of the License, or
# (at your option) any later version.
#
# wolfHAL is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; if not, write to the Free Software
# Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1335, USA
#

_BOARD_DIR := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))

# NXP i.MX6Q SABRE Lite as QEMU emulates it (sabrelite machine). Runs on
# QEMU only: make BOARD=imx6q_sabrelite qemu
PLATFORM = imx6q
TESTS ?= uart imx_uart

GCC = $(GCC_PATH)arm-none-eabi-gcc
LD = $(GCC_PATH)arm-none-eabi-gcc
OBJCOPY = $(GCC_PATH)arm-none-eabi-objcopy

# The MMU is off, so all memory is Device memory: no unaligned accesses.
CFLAGS += -Wall -Werror $(INCLUDE) -g3 -Os -ffunction-sections -fdata-sections \
 -ffreestanding -nostdlib -mcpu=cortex-a9 -marm -mno-unaligned-access \
 -DPLATFORM_IMX6Q -MMD -MP
LDFLAGS = -mcpu=cortex-a9 -marm -ffreestanding -nostartfiles -static \
 -Wl,--gc-sections -Wl,--build-id=none -Wl,--no-warn-rwx-segments

LINKER_SCRIPT ?= $(_BOARD_DIR)/linker.ld

INCLUDE += -I$(_BOARD_DIR)

BOARD_SOURCE = $(_BOARD_DIR)/startup.c
BOARD_SOURCE += $(_BOARD_DIR)/wolfHAL_board.c
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*.c)
BOARD_SOURCE += $(WHAL_DIR)/src/gpio/gpio.c
BOARD_SOURCE += $(WHAL_DIR)/src/uart/uart.c
BOARD_SOURCE += $(WHAL_DIR)/src/uart/imx_uart.c

# Run the tests on QEMU (sabrelite machine, in qemu-system-arm 8.2 and
# later). UART1 (results) goes to qemu.out, UART2 (platform tests) nowhere.
# The tests never exit, so QEMU is stopped once the results are out.
QEMU ?= qemu-system-arm
QEMU_TIMEOUT ?= 60
QEMU_OUT = $(BUILD_DIR)/qemu.out

.PHONY: qemu
qemu: $(BUILD_DIR)/test_hw.elf
	@rm -f $(QEMU_OUT)
	@$(QEMU) -M sabrelite -m 1G -display none -monitor none \
	 -serial file:$(QEMU_OUT) -serial null \
	 -device loader,file=$<,cpu-num=0 & pid=$$!; \
	 i=0; \
	 while [ $$i -lt $(QEMU_TIMEOUT) ] && \
	       ! grep -q 'Failed: [0-9]' $(QEMU_OUT) 2>/dev/null; do \
	     sleep 1; i=$$((i + 1)); \
	 done; \
	 kill $$pid 2>/dev/null; wait $$pid 2>/dev/null; \
	 tr -d '\r' < $(QEMU_OUT); \
	 grep -q 'Failed: 0$$' $(QEMU_OUT)
