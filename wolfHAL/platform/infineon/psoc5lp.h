/* psoc5lp.h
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

#ifndef WHAL_PSOC5LP_H
#define WHAL_PSOC5LP_H

#include <wolfHAL/platform/arm/cortex_m3.h>
#include <wolfHAL/clock/psoc5lp_clock.h>
#include <wolfHAL/gpio/psoc5lp_gpio.h>
#include <wolfHAL/misc/psoc5lp_udb.h>
#include <wolfHAL/uart/psoc5lp_uart.h>
#include <wolfHAL/flash/psoc5lp_flash.h>

/*
 * @file psoc5lp.h
 * @brief Infineon (Cypress) PSoC 5LP CY8C58LP device instances.
 *
 * Addresses from the PSoC 5LP registers technical reference manual.
 * SRAM is 64 KB at 0x1FFF8000-0x20007FFF, split across the code and system
 * buses at 0x20000000.
 */

#define WHAL_PSOC5LP_FLASH_BASE        0x00000000
#define WHAL_PSOC5LP_FLASH_SIZE        0x40000
/* With ECC disabled, 32 configuration bytes per 256-byte row */
#define WHAL_PSOC5LP_FLASH_CFG_BASE    0x48000000
#define WHAL_PSOC5LP_FLASH_DRIVER      &whal_Psoc5lp_Flash_Driver

#define WHAL_PSOC5LP_GPIO_BASE         0x40005000 /* PRT0_PC0 */
#define WHAL_PSOC5LP_GPIO_DRIVER       &whal_Psoc5lp_Gpio_Driver

#define WHAL_PSOC5LP_UART_DRIVER       &whal_Psoc5lp_Uart_Driver

#endif /* WHAL_PSOC5LP_H */
