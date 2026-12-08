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

/* Example board configuration for the NXP i.MX6Q SABRE Lite on QEMU */

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/reg.h>
#include "wolfHAL_board.h"

/* Cortex-A9 global timer (Cortex-A9 MPCore TRM 4.4). */
#define GTIMER_BASE    (WHAL_IMX6Q_A9MPCORE_BASE + 0x200)
#define GTIMER_CNT_LO  0x00
#define GTIMER_CNT_HI  0x04
#define GTIMER_CTRL    0x08
#define GTIMER_CTRL_EN (1UL << 0)

/* 64-bit count: read the high word again in case the low word wrapped. */
static uint64_t Board_TimerCount(void)
{
    uint32_t hi;
    uint32_t lo;

    do {
        hi = whal_Reg32_Read(GTIMER_BASE, GTIMER_CNT_HI);
        lo = whal_Reg32_Read(GTIMER_BASE, GTIMER_CNT_LO);
    } while (hi != whal_Reg32_Read(GTIMER_BASE, GTIMER_CNT_HI));

    return ((uint64_t)hi << 32) | lo;
}

#ifdef WHAL_CFG_64BIT_TICK
uint64_t Board_GetTick(void)
{
    return Board_TimerCount() / (BOARD_GTIMER_HZ / 1000);
}
#else
uint32_t Board_GetTick(void)
{
    return (uint32_t)(Board_TimerCount() / (BOARD_GTIMER_HZ / 1000));
}
#endif

whal_Timeout g_whalTimeout = {
    .timeoutTicks = 1000, /* 1s timeout */
    .GetTick = Board_GetTick,
};

/* UART1, the test console */
whal_Uart g_whalUart = {
    .base = WHAL_IMX6Q_UART1_BASE,
    .driver = WHAL_IMX6Q_UART_DRIVER,
    .cfg = &(whal_Imx_Uart_Cfg) {
        .rfdiv = WHAL_IMX_UART_RFDIV_2,
        .ubir = WHAL_IMX_UART_UBIR,
        .ubmr = WHAL_IMX_UART_UBMR(BOARD_UART_REF_HZ, BOARD_UART_BAUD),
        .format = WHAL_IMX_UART_FORMAT_8N1,
        .timeout = &g_whalTimeout,
    },
};

void Board_WaitMs(size_t ms)
{
    uint64_t start = Board_TimerCount();
    uint64_t ticks = (uint64_t)(BOARD_GTIMER_HZ / 1000) * ms;

    while ((Board_TimerCount() - start) < ticks) {
    }
}

whal_Error Board_Init(void)
{
    /* Clocks and pins: QEMU needs none. */
    whal_Reg32_Write(GTIMER_BASE, GTIMER_CTRL, GTIMER_CTRL_EN);

    return whal_Uart_Init(&g_whalUart);
}

whal_Error Board_Deinit(void)
{
    return whal_Uart_Deinit(&g_whalUart);
}
