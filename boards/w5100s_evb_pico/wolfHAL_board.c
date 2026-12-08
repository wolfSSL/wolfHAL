/* wolfHAL_board.c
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

/* Board configuration for the WIZnet W5100S-EVB-Pico */

#include <stdint.h>
#include <stddef.h>
#include "wolfHAL_board.h"
#include <wolfHAL/platform/raspberrypi/rp2040.h>
#include "wolfHAL_peripheral.h"

#define BOARD_PERIPHS (WHAL_RP2040_RESET_IO_BANK0 | \
                       WHAL_RP2040_RESET_PADS_BANK0 | \
                       WHAL_RP2040_RESET_UART0 | \
                       WHAL_RP2040_RESET_SPI0 | \
                       WHAL_RP2040_RESET_TIMER)

/* W5100S RSTn low pulse, then the time before it answers on SPI. */
#define ETH_RESET_PULSE_MS  2
#define ETH_RESET_WAIT_MS   70

/* SysTick timing */
volatile uint32_t g_tick = 0;

void SysTick_Handler()
{
    g_tick++;
}

uint32_t Board_GetTick(void)
{
    return g_tick;
}

whal_Timeout g_whalTimeout = {
    .timeoutTicks = 1000, /* 1s timeout */
    .GetTick = Board_GetTick,
};

/* The Ethernet driver polls through SPI, which restarts its own timeout on
 * every transfer, so the two cannot share one. */
whal_Timeout g_whalEthTimeout = {
    .timeoutTicks = 1000, /* 1s timeout */
    .GetTick = Board_GetTick,
};

/* UART0 console, 115200 8N1 */
whal_Uart g_whalUart = {
    .base = WHAL_RP2040_UART0_BASE,
    /* .driver: direct API mapping */
    .cfg = &(whal_Pl011_Uart_Cfg) {
        .ibrd = WHAL_PL011_UART_IBRD(BOARD_SYS_HZ, 115200),
        .fbrd = WHAL_PL011_UART_FBRD(BOARD_SYS_HZ, 115200),
        .lcrH = WHAL_PL011_UART_LCRH_8N1_FIFO,
        .timeout = &g_whalTimeout,
    },
};

/* SPI0 to the W5100S */
whal_Spi g_whalSpi = {
    .base = WHAL_RP2040_SPI0_BASE,
    /* .driver: direct API mapping */
    .cfg = &(whal_Pl022_Spi_Cfg) {
        .pclk = BOARD_SYS_HZ,
        .timeout = &g_whalTimeout,
    },
};

/* The W5100S takes SPI mode 0 or 3; 31.25 MHz is clk_peri / 4. */
whal_Spi_ComCfg g_whalEthSpiComCfg = {
    .freq = 33300000,
    .mode = WHAL_SPI_MODE_0,
    .wordSz = 8,
    .dataLines = 1,
};

/* 12 MHz / 1 * 125 = 1500 MHz VCO, / 6 / 2 = 125 MHz */
static const whal_Rp2040_Clock_PllCfg g_pllSys = {
    .refdiv = 1,
    .fbdiv = 125,
    .postdiv1 = 6,
    .postdiv2 = 2,
};

void Board_WaitMs(size_t ms)
{
    uint32_t startCount = g_tick;
    while ((g_tick - startCount) < ms)
        ;
}

whal_Error Board_Init(void)
{
    whal_Error err;

    /* About 1 ms of crystal startup at 12 MHz (units of 256 cycles). */
    err = whal_Rp2040_Clock_EnableXosc(47);
    if (err)
        return err;
    err = whal_Rp2040_Clock_SetRefClock(WHAL_RP2040_CLOCK_REF_SRC_XOSC);
    if (err)
        return err;
    /* Off the PLL while it is reprogrammed; an earlier stage may have left
     * clk_sys on it. */
    err = whal_Rp2040_Clock_SetSysClock(WHAL_RP2040_CLOCK_SYS_SRC_REF);
    if (err)
        return err;
    err = whal_Rp2040_Clock_EnablePllSys(&g_pllSys);
    if (err)
        return err;
    err = whal_Rp2040_Clock_SetSysClock(WHAL_RP2040_CLOCK_SYS_SRC_PLL_SYS);
    if (err)
        return err;
    err = whal_Rp2040_Clock_EnablePeriClock(WHAL_RP2040_CLOCK_PERI_SRC_SYS);
    if (err)
        return err;
    err = whal_Rp2040_Watchdog_Ext_EnableTick(BOARD_WATCHDOG_DEV,
                                               BOARD_XOSC_HZ);
    if (err)
        return err;
    err = whal_Rp2040_Clock_SetWatchdogResetScope(WHAL_RP2040_PSM_WDSEL_ALL);
    if (err)
        return err;
    err = whal_Rp2040_Clock_EnablePeriph(BOARD_PERIPHS);
    if (err)
        return err;

    err = whal_Gpio_Init(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    err = whal_Uart_Init(&g_whalUart);
    if (err)
        return err;
    err = whal_Spi_Init(&g_whalSpi);
    if (err)
        return err;
    err = whal_Timer_Init(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    err = whal_Timer_Start(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    err = whal_Flash_Init(BOARD_FLASH_DEV);
    if (err)
        return err;
    err = whal_Rng_Init(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Gpio_Set(WHAL_INTERNAL_DEV, ETH_RST_PIN, 0);
    if (err)
        return err;
    Board_WaitMs(ETH_RESET_PULSE_MS);
    err = whal_Gpio_Set(WHAL_INTERNAL_DEV, ETH_RST_PIN, 1);
    if (err)
        return err;
    Board_WaitMs(ETH_RESET_WAIT_MS);
    err = whal_Eth_Init(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    err = whal_EthPhy_Init(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = Peripheral_Init();
    if (err)
        return err;

    return WHAL_SUCCESS;
}

whal_Error Board_Deinit(void)
{
    whal_Error err;

    err = Peripheral_Deinit();
    if (err)
        return err;
    err = whal_EthPhy_Deinit(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    err = whal_Eth_Deinit(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    err = whal_Rng_Deinit(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    err = whal_Flash_Deinit(BOARD_FLASH_DEV);
    if (err)
        return err;
    err = whal_Timer_Stop(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    err = whal_Timer_Deinit(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    err = whal_Spi_Deinit(&g_whalSpi);
    if (err)
        return err;
    err = whal_Uart_Deinit(&g_whalUart);
    if (err)
        return err;
    err = whal_Gpio_Deinit(WHAL_INTERNAL_DEV);
    if (err)
        return err;
    return whal_Rp2040_Clock_DisablePeriph(BOARD_PERIPHS);
}
