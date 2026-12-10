/* wolfHAL_board.h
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

#ifndef WOLFHAL_BOARD_H
#define WOLFHAL_BOARD_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/wolfHAL.h>
#include <wolfHAL/platform/infineon/psoc5lp.h>

/* CY8CKIT-059: CY8C5888LTI-LP097 from the 3 MHz IMO, PLL 72 MHz master and
 * bus clock. */
#define BOARD_SYS_HZ    72000000
#define BOARD_UART_BAUD 115200

extern whal_Uart g_whalUart;
extern whal_Timeout g_whalTimeout;
extern volatile uint32_t g_tick;

enum {
    LED_PIN,
    BUTTON_PIN,
    UART_RX_PIN,
    UART_TX_PIN,
    PIN_COUNT,
};

#define BOARD_LED_PIN LED_PIN

/* The last three 16 KB sectors are clear of the test image */
#define BOARD_FLASH_START_ADDR WHAL_PSOC5LP_FLASH_BASE
#define BOARD_FLASH_SIZE       WHAL_PSOC5LP_FLASH_SIZE
#define BOARD_FLASH_TEST_ADDR  0x3C000
#define BOARD_FLASH_SECTOR_SZ  WHAL_PSOC5LP_FLASH_SECTOR_SZ

/* BOARD_*_DEV: how this board reaches each peripheral. */
#define BOARD_GPIO_DEV     WHAL_INTERNAL_DEV
#define BOARD_UART_DEV     (&g_whalUart)
#define BOARD_FLASH_DEV    ((whal_Flash *)&whal_Psoc5lp_Flash_Dev)

/* Flash dev initializer - singleton defined in psoc5lp_flash.c. */
#define WHAL_CFG_PSOC5LP_FLASH_DEV { \
    .driver = WHAL_PSOC5LP_FLASH_DRIVER, \
    .base   = WHAL_PSOC5LP_FLASH_BASE, \
    .cfg    = (void *)&(const whal_Psoc5lp_Flash_Cfg){ \
        .startAddr = WHAL_PSOC5LP_FLASH_BASE, \
        .size      = WHAL_PSOC5LP_FLASH_SIZE, \
        .cfgBase   = WHAL_PSOC5LP_FLASH_CFG_BASE, \
        .timeout   = &g_whalTimeout, \
    }, \
}

/* GPIO dev initializer - singleton defined in psoc5lp_gpio.c. */
#define WHAL_CFG_PSOC5LP_GPIO_DEV { \
    .base = WHAL_PSOC5LP_GPIO_BASE, \
    .cfg = (void *)&(const whal_Psoc5lp_Gpio_Cfg){ \
        .pinCfg = (const whal_Psoc5lp_Gpio_PinCfg[PIN_COUNT]){ \
            /* LED P2[1], active high; SW1 P2[2] to ground */ \
            [LED_PIN] = WHAL_PSOC5LP_GPIO_PIN(2, 1, \
                WHAL_PSOC5LP_GPIO_DM_STRONG, 0, 0), \
            [BUTTON_PIN] = WHAL_PSOC5LP_GPIO_PIN(2, 2, \
                WHAL_PSOC5LP_GPIO_DM_PULLUP, 1, 0), \
            /* KitProg USB-UART: RX P12[6], TX P12[7]. TX is held idle */ \
            /* until Board_Init hands it to the UDBs */ \
            [UART_RX_PIN] = WHAL_PSOC5LP_GPIO_PIN(12, 6, \
                WHAL_PSOC5LP_GPIO_DM_INPUT, 0, 0), \
            [UART_TX_PIN] = WHAL_PSOC5LP_GPIO_PIN(12, 7, \
                WHAL_PSOC5LP_GPIO_DM_STRONG, 1, 0), \
        }, \
        .pinCount = PIN_COUNT, \
    }, \
}

/* SysTick dev initializer - singleton defined in systick.c. */
#define WHAL_CFG_SYSTICK_DEV { \
    .base = WHAL_CORTEX_M3_SYSTICK_BASE, \
    /* .driver: direct API mapping */ \
    .cfg  = (void *)&(const whal_SysTick_Cfg){ \
        .cyclesPerTick = BOARD_SYS_HZ / 1000, \
        .clkSrc  = WHAL_SYSTICK_CLKSRC_SYSCLK, \
        .tickInt = WHAL_SYSTICK_TICKINT_ENABLED, \
    }, \
}

whal_Error Board_Init(void);
whal_Error Board_Deinit(void);
void Board_WaitMs(size_t ms);

#endif /* WOLFHAL_BOARD_H */
