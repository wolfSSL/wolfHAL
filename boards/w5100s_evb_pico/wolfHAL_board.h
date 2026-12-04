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
#include <wolfHAL/platform/raspberrypi/rp2040.h>
#include <wolfHAL/eth/w5100s_eth.h>
#include <wolfHAL/eth_phy/w5100s_eth_phy.h>

/* WIZnet W5100S-EVB-Pico: RP2040, 12 MHz crystal, 2 MB W25Q16JV flash,
 * W5100S on SPI0. */

#define BOARD_XOSC_HZ   12000000
#define BOARD_SYS_HZ    125000000

extern whal_Uart g_whalUart;
extern whal_Spi g_whalSpi;
extern whal_Spi_ComCfg g_whalEthSpiComCfg;
extern whal_Timeout g_whalTimeout;
extern whal_Timeout g_whalEthTimeout;
extern volatile uint32_t g_tick;

enum {
    LED_PIN,
    UART_TX_PIN,
    UART_RX_PIN,
    ETH_MISO_PIN,
    ETH_CS_PIN,
    ETH_SCK_PIN,
    ETH_MOSI_PIN,
    ETH_RST_PIN,
    ETH_INT_PIN,
    PIN_COUNT,
};

#define BOARD_LED_PIN LED_PIN

/* The last sector, clear of any image a test may be running from. */
#define BOARD_FLASH_START_ADDR 0x10000000
#define BOARD_FLASH_SIZE       0x200000
#define BOARD_FLASH_TEST_ADDR  0x101FF000
#define BOARD_FLASH_SECTOR_SZ  0x1000

#define BOARD_ETH_TX_BUF_SIZE  WHAL_W5100S_ETH_FRAME_MAX

/* BOARD_*_DEV: how this board reaches each peripheral. */
#define BOARD_GPIO_DEV     WHAL_INTERNAL_DEV
#define BOARD_UART_DEV     (&g_whalUart)
#define BOARD_SPI_DEV      (&g_whalSpi)
#define BOARD_FLASH_DEV    ((whal_Flash *)&whal_Rp2040_Flash_Dev)
#define BOARD_RNG_DEV      WHAL_INTERNAL_DEV
#define BOARD_ETH_DEV      WHAL_INTERNAL_DEV
#define BOARD_ETH_PHY_DEV  WHAL_INTERNAL_DEV
#define BOARD_WATCHDOG_DEV WHAL_INTERNAL_DEV

/* GPIO dev initializer - singleton defined in rp2040_gpio.c. */
#define WHAL_CFG_RP2040_GPIO_DEV { \
    .base = WHAL_RP2040_GPIO_BASE, \
    .cfg = (void *)&(const whal_Rp2040_Gpio_Cfg){ \
        .pinCfg = (const whal_Rp2040_Gpio_PinCfg[PIN_COUNT]){ \
            /* Green user LED */ \
            [LED_PIN] = WHAL_RP2040_GPIO_PIN(25, WHAL_RP2040_GPIO_FUNC_SIO, \
                WHAL_RP2040_GPIO_DIR_OUT, WHAL_RP2040_GPIO_PULL_NONE, 0), \
            /* UART0 console */ \
            [UART_TX_PIN] = WHAL_RP2040_GPIO_PIN(0, WHAL_RP2040_GPIO_FUNC_UART, \
                0, WHAL_RP2040_GPIO_PULL_NONE, 0), \
            [UART_RX_PIN] = WHAL_RP2040_GPIO_PIN(1, WHAL_RP2040_GPIO_FUNC_UART, \
                0, WHAL_RP2040_GPIO_PULL_UP, 0), \
            /* W5100S on SPI0; chip select and reset idle high */ \
            [ETH_MISO_PIN] = WHAL_RP2040_GPIO_PIN(16, WHAL_RP2040_GPIO_FUNC_SPI, \
                0, WHAL_RP2040_GPIO_PULL_NONE, 0), \
            [ETH_CS_PIN] = WHAL_RP2040_GPIO_PIN(17, WHAL_RP2040_GPIO_FUNC_SIO, \
                WHAL_RP2040_GPIO_DIR_OUT, WHAL_RP2040_GPIO_PULL_NONE, 1), \
            [ETH_SCK_PIN] = WHAL_RP2040_GPIO_PIN(18, WHAL_RP2040_GPIO_FUNC_SPI, \
                0, WHAL_RP2040_GPIO_PULL_NONE, 0), \
            [ETH_MOSI_PIN] = WHAL_RP2040_GPIO_PIN(19, WHAL_RP2040_GPIO_FUNC_SPI, \
                0, WHAL_RP2040_GPIO_PULL_NONE, 0), \
            [ETH_RST_PIN] = WHAL_RP2040_GPIO_PIN(20, WHAL_RP2040_GPIO_FUNC_SIO, \
                WHAL_RP2040_GPIO_DIR_OUT, WHAL_RP2040_GPIO_PULL_NONE, 1), \
            [ETH_INT_PIN] = WHAL_RP2040_GPIO_PIN(21, WHAL_RP2040_GPIO_FUNC_SIO, \
                WHAL_RP2040_GPIO_DIR_IN, WHAL_RP2040_GPIO_PULL_UP, 0), \
        }, \
        .pinCount = PIN_COUNT, \
    }, \
}

/* Flash dev initializer - singleton defined in rp2040_flash.c. */
#define WHAL_CFG_RP2040_FLASH_DEV { \
    .driver = WHAL_RP2040_FLASH_DRIVER, \
    .cfg    = (void *)&(const whal_Rp2040_Flash_Cfg){ \
        .startAddr = BOARD_FLASH_START_ADDR, \
        .size      = BOARD_FLASH_SIZE, \
    }, \
}

/* RNG dev initializer - singleton defined in rp2040_rng.c. */
#define WHAL_CFG_RP2040_RNG_DEV { \
    .base = WHAL_RP2040_ROSC_BASE, \
    .cfg  = (void *)&(const whal_Rp2040_Rng_Cfg){ \
        .maxPairs = 1000, \
    }, \
}

/* W5100S dev initializer - singleton defined in w5100s_eth.c. */
#define WHAL_CFG_W5100S_ETH_DEV { \
    .macAddr = {0x02, 0x57, 0x4F, 0x51, 0x00, 0x01}, \
    .cfg     = (void *)&(const whal_W5100s_Eth_Cfg){ \
        .spiDev    = &g_whalSpi, \
        .spiComCfg = &g_whalEthSpiComCfg, \
        .gpioDev   = WHAL_INTERNAL_DEV, \
        .csPin     = ETH_CS_PIN, \
        .timeout   = &g_whalEthTimeout, \
    }, \
}

/* W5100S PHY dev initializer - singleton defined in w5100s_eth_phy.c. */
#define WHAL_CFG_W5100S_ETH_PHY_DEV { \
    .eth = WHAL_INTERNAL_DEV, \
}

/* Watchdog dev initializer - singleton defined in rp2040_watchdog.c. */
#define WHAL_CFG_RP2040_WATCHDOG_DEV { \
    .base = WHAL_RP2040_WATCHDOG_BASE, \
    .cfg  = (void *)&(const whal_Rp2040_Watchdog_Cfg){ \
        .timeoutUs = 100000, \
        .pauseDbg  = 1, \
    }, \
}

/* SysTick dev initializer - singleton defined in systick.c. */
#define WHAL_CFG_SYSTICK_DEV { \
    .base = WHAL_CORTEX_M0PLUS_SYSTICK_BASE, \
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
