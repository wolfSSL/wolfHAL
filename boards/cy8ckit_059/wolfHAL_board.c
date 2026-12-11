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

/* Board configuration for the Infineon CY8CKIT-059 PSoC 5LP prototyping
 * kit */

#include <stdint.h>
#include <stddef.h>
#include "wolfHAL_board.h"
#include "wolfHAL_peripheral.h"
#include "udb_uart_cfg.h"

/* Keeps the SWD port enabled after start-up */
#define MLOGIC_DEBUG        0x400046E8
#define MLOGIC_DEBUG_SWD_EN 0x04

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

/* UART */
whal_Uart g_whalUart = {
    .base = 0,
    /* .driver: direct API mapping */
    .cfg = &(whal_Psoc5lp_Uart_Cfg) {
        .start = g_udbUartStart,
        .startCount = UDB_UART_START_COUNT,
        .stop = g_udbUartStop,
        .stopCount = UDB_UART_STOP_COUNT,
        .regs = {
            .txStatus = UDB_TX_STS,
            .txFifo = UDB_TX_FIFO,
            .rxStatus = UDB_RX_STS,
            .rxFifo = UDB_RX_FIFO,
        },
        .timeout = &g_whalTimeout,
    },
};

/* UART TX on P12[7], driven by the UDBs */
static const whal_Psoc5lp_Gpio_PinCfg g_uartTxPin =
    WHAL_PSOC5LP_GPIO_PIN(12, 7, WHAL_PSOC5LP_GPIO_DM_STRONG, 1, 1);

void Board_WaitMs(size_t ms)
{
    uint32_t startCount = g_tick;
    while ((g_tick - startCount) < ms)
        ;
}

whal_Error Board_Init(void)
{
    whal_Error err;

    *(volatile uint8_t *)MLOGIC_DEBUG |= MLOGIC_DEBUG_SWD_EN;

    /* 3 MHz IMO * 24 = 72 MHz */
    err = whal_Psoc5lp_Clock_EnablePll(&(whal_Psoc5lp_Clock_PllCfg){
        .busHz = BOARD_SYS_HZ, .p = 24, .q = 0,
    });
    if (err)
        return err;

    /* 72 MHz / 78 = 923 kHz, 8 x 115385 baud (0.16% fast) */
    err = whal_Psoc5lp_Clock_EnableDigital(UDB_UART_CLK_DIV,
        (BOARD_SYS_HZ + 4 * BOARD_UART_BAUD) / (8 * BOARD_UART_BAUD), 0x18);
    if (err)
        return err;

    err = whal_Gpio_Init(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Timer_Init(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Timer_Start(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    /* Powered after Init: see psoc5lp_uart.h */
    whal_Psoc5lp_Clock_DisableUdb();
    err = whal_Psoc5lp_Udb_Load(&g_udbUartCfg);
    if (err)
        return err;
    err = whal_Uart_Init(&g_whalUart);
    if (err)
        return err;
    whal_Psoc5lp_Clock_EnableUdb();

    err = whal_Psoc5lp_Gpio_Ext_ConfigPin(WHAL_PSOC5LP_GPIO_BASE,
                                          &g_uartTxPin);
    if (err)
        return err;

    whal_Psoc5lp_Clock_EnableSpc();
    err = whal_Flash_Init(BOARD_FLASH_DEV);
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

    err = whal_Timer_Stop(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Timer_Deinit(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Flash_Deinit(BOARD_FLASH_DEV);
    if (err)
        return err;

    /* Stopped before its pins go: see psoc5lp_uart.h */
    err = whal_Uart_Deinit(&g_whalUart);
    if (err)
        return err;
    whal_Psoc5lp_Udb_Stop();

    err = whal_Gpio_Deinit(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    whal_Psoc5lp_Clock_DisableUdb();
    return whal_Psoc5lp_Clock_DisableDigital(UDB_UART_CLK_DIV);
}
