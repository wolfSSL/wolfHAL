/* rp2040.h
 *
 * Copyright (C) 2026 wolfSSL Inc.
 *
 * This file is part of wolfHAL.
 *
 * wolfHAL is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * wolfHAL is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1335, USA
 */

#ifndef WHAL_RP2040_H
#define WHAL_RP2040_H

#include <wolfHAL/platform/arm/cortex_m0plus.h>
#include <wolfHAL/clock/rp2040_clock.h>
#include <wolfHAL/gpio/rp2040_gpio.h>
#include <wolfHAL/uart/pl011_uart.h>
#include <wolfHAL/spi/pl022_spi.h>
#include <wolfHAL/flash/rp2040_flash.h>
#include <wolfHAL/rng/rp2040_rng.h>
#include <wolfHAL/watchdog/rp2040_watchdog.h>

/*
 * @file rp2040.h
 * @brief Raspberry Pi RP2040 device instances.
 *
 * Base addresses from the RP2040 datasheet 2.2 (address map). UART0/1 are
 * Arm PL011 and SPI0/1 are Arm PL022, both clocked from clk_peri.
 */

#define WHAL_RP2040_XIP_BASE      0x10000000
#define WHAL_RP2040_SRAM_BASE     0x20000000

#define WHAL_RP2040_GPIO_BASE     0xD0000000 /* SIO */
#define WHAL_RP2040_GPIO_DRIVER   &whal_Rp2040_Gpio_Driver

#define WHAL_RP2040_UART0_BASE    0x40034000
#define WHAL_RP2040_UART0_DRIVER  &whal_Pl011_Uart_Driver
#define WHAL_RP2040_UART1_BASE    0x40038000
#define WHAL_RP2040_UART1_DRIVER  &whal_Pl011_Uart_Driver

#define WHAL_RP2040_SPI0_BASE     0x4003C000
#define WHAL_RP2040_SPI0_DRIVER   &whal_Pl022_Spi_Driver
#define WHAL_RP2040_SPI1_BASE     0x40040000
#define WHAL_RP2040_SPI1_DRIVER   &whal_Pl022_Spi_Driver

#define WHAL_RP2040_FLASH_DRIVER  &whal_Rp2040_Flash_Driver

#define WHAL_RP2040_ROSC_BASE     0x40060000
#define WHAL_RP2040_RNG_DRIVER    &whal_Rp2040_Rng_Driver

#define WHAL_RP2040_WATCHDOG_BASE 0x40058000
#define WHAL_RP2040_WATCHDOG_DRIVER    &whal_Rp2040_Watchdog_Driver

#endif /* WHAL_RP2040_H */
