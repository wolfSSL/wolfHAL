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

_BOARD_DIR := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))

PLATFORM = rp2040
TESTS ?= gpio timer flash uart rng eth

GCC = $(GCC_PATH)arm-none-eabi-gcc
LD = $(GCC_PATH)arm-none-eabi-gcc
OBJCOPY = $(GCC_PATH)arm-none-eabi-objcopy

CFLAGS += -Wall -Werror $(INCLUDE) -g3 -Os -ffunction-sections -fdata-sections \
 -ffreestanding -nostdlib -mcpu=cortex-m0plus -mthumb \
 -DPLATFORM_RP2040 -MMD -MP \
 -DWHAL_CFG_RP2040_GPIO_DIRECT_API_MAPPING \
 -DWHAL_CFG_PL011_UART_DIRECT_API_MAPPING \
 -DWHAL_CFG_PL022_SPI_DIRECT_API_MAPPING \
 -DWHAL_CFG_RP2040_RNG_DIRECT_API_MAPPING \
 -DWHAL_CFG_W5100S_ETH_DIRECT_API_MAPPING \
 -DWHAL_CFG_W5100S_ETH_PHY_DIRECT_API_MAPPING \
 -DWHAL_CFG_RP2040_WATCHDOG_DIRECT_API_MAPPING \
 -DWHAL_CFG_SYSTICK_TIMER_DIRECT_API_MAPPING
LDFLAGS = -mcpu=cortex-m0plus -mthumb -ffreestanding -nostartfiles \
 -Wl,--omagic -Wl,--gc-sections -static

LINKER_SCRIPT ?= $(_BOARD_DIR)/linker.ld

INCLUDE += -I$(_BOARD_DIR) -I$(WHAL_DIR)/boards/peripheral

BOARD_SOURCE = $(_BOARD_DIR)/boot2.c
BOARD_SOURCE += $(_BOARD_DIR)/ivt.c
BOARD_SOURCE += $(_BOARD_DIR)/wolfHAL_board.c
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/flash.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/crypto.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/sensor.c)
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/block.c)
BOARD_SOURCE += $(WHAL_DIR)/src/gpio/rp2040_gpio.c
BOARD_SOURCE += $(WHAL_DIR)/src/uart/pl011_uart.c
BOARD_SOURCE += $(WHAL_DIR)/src/spi/pl022_spi.c
BOARD_SOURCE += $(WHAL_DIR)/src/flash/rp2040_flash.c
BOARD_SOURCE += $(WHAL_DIR)/src/rng/rp2040_rng.c
BOARD_SOURCE += $(WHAL_DIR)/src/eth/w5100s_eth.c
BOARD_SOURCE += $(WHAL_DIR)/src/eth_phy/w5100s_eth_phy.c
BOARD_SOURCE += $(WHAL_DIR)/src/watchdog/rp2040_watchdog.c
BOARD_SOURCE += $(wildcard $(WHAL_DIR)/src/*/systick.c)

include $(WHAL_DIR)/boards/peripheral/board.mk

# Flashing is by UF2 over the boot ROM USB loader (hold BOOTSEL at power
# up): convert the .bin with a UF2 tool (family 0xE48BFF56, base
# 0x10000000) and copy it to the RPI-RP2 drive.
