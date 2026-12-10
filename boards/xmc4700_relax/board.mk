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

PLATFORM = xmc4
TESTS ?= clock gpio timer flash eth uart

GCC = $(GCC_PATH)arm-none-eabi-gcc
LD = $(GCC_PATH)arm-none-eabi-ld
OBJCOPY = $(GCC_PATH)arm-none-eabi-objcopy

CFLAGS += -Wall -Werror $(INCLUDE) -g3 -Os -ffunction-sections -fdata-sections \
 -ffreestanding -nostdlib -mcpu=cortex-m4 -mfloat-abi=hard \
 -mfpu=fpv4-sp-d16 -mthumb \
 -DPLATFORM_XMC4 -MMD -MP \
 -DWHAL_CFG_XMC4_GPIO_DIRECT_API_MAPPING \
 -DWHAL_CFG_XMC4_UART_DIRECT_API_MAPPING \
 -DWHAL_CFG_XMC4_ETH_DIRECT_API_MAPPING \
 -DWHAL_CFG_KSZ8081_ETH_PHY_DIRECT_API_MAPPING \
 -DWHAL_CFG_SYSTICK_TIMER_DIRECT_API_MAPPING
LDFLAGS = --omagic -static --gc-sections

LINKER_SCRIPT ?= $(_BOARD_DIR)/linker.ld

INCLUDE += -I$(_BOARD_DIR) -I$(WHAL_DIR)/boards/peripheral

BOARD_SOURCE = $(_BOARD_DIR)/ivt.c
BOARD_SOURCE += $(_BOARD_DIR)/wolfHAL_board.c
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/flash.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/rng.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/crypto.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/sensor.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/block.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/xmc4_*.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/ksz8081_*.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/systick.c)

# Peripheral devices
include $(WHAL_DIR)/boards/peripheral/board.mk

# Flash via the on-board J-Link: make flash BOARD=<board> IMAGE=<path/to/bin>
JLINKEXE ?= JLinkExe
JLINK_SERIAL ?=
JLINK_SCRIPT = $(BUILD_DIR)/flash.jlink

.PHONY: flash
flash:
	@test -n "$(IMAGE)" || { echo "IMAGE=<path/to/image> required" >&2; exit 1; }
	@mkdir -p $(BUILD_DIR)
	@printf 'r\nh\nloadbin %s,0x0C000000\nverifybin %s,0x0C000000\nr\ng\nq\n' \
	 $(IMAGE) $(IMAGE) > $(JLINK_SCRIPT)
	$(JLINKEXE) $(if $(JLINK_SERIAL),-USB $(JLINK_SERIAL)) -device XMC4700-2048 \
	 -if SWD -speed 4000 -autoconnect 1 -NoGui 1 -CommandFile $(JLINK_SCRIPT)
