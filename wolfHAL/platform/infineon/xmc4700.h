/* xmc4700.h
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

#ifndef WHAL_XMC4700_H
#define WHAL_XMC4700_H

#include <wolfHAL/platform/arm/cortex_m4.h>
#include <wolfHAL/clock/xmc4_clock.h>
#include <wolfHAL/gpio/xmc4_gpio.h>
#include <wolfHAL/uart/xmc4_uart.h>
#include <wolfHAL/flash/xmc4_flash.h>
#include <wolfHAL/eth/xmc4_eth.h>

/*
 * @file xmc4700.h
 * @brief Infineon XMC4700 device instances.
 *
 * Base addresses from the XMC4700/XMC4800 reference manual, Table 5-6
 * (memory map). The USIC channels are clocked from fPERIPH.
 */

#define WHAL_XMC4700_FLASH_BASE        0x0C000000 /* uncached alias */
#define WHAL_XMC4700_FLASH_CACHED_BASE 0x08000000
#define WHAL_XMC4700_FLASH_SIZE        0x200000
#define WHAL_XMC4700_FLASH_DRIVER      &whal_Xmc4_Flash_Driver

#define WHAL_XMC4700_GPIO_BASE         0x48028000 /* PORT0 */
#define WHAL_XMC4700_GPIO_DRIVER       &whal_Xmc4_Gpio_Driver

#define WHAL_XMC4700_USIC0_CH0_BASE    0x40030000
#define WHAL_XMC4700_USIC0_CH1_BASE    0x40030200
#define WHAL_XMC4700_USIC1_CH0_BASE    0x48020000
#define WHAL_XMC4700_USIC1_CH1_BASE    0x48020200
#define WHAL_XMC4700_USIC2_CH0_BASE    0x48024000
#define WHAL_XMC4700_USIC2_CH1_BASE    0x48024200
#define WHAL_XMC4700_UART_DRIVER       &whal_Xmc4_Uart_Driver

#define WHAL_XMC4700_ETH0_BASE         0x5000C000
#define WHAL_XMC4700_ETH0_CON          0x50004040 /* SCU-side port control */
#define WHAL_XMC4700_ETH_DRIVER        &whal_Xmc4_Eth_Driver

#endif /* WHAL_XMC4700_H */
