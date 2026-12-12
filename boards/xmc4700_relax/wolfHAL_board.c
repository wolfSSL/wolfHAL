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

/* Board configuration for the Infineon XMC4700 Relax Kit */

#include <stdint.h>
#include <stddef.h>
#include "wolfHAL_board.h"
#include "wolfHAL_peripheral.h"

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

/* The PHY reset wait polls over MDIO, and every MDIO transfer restarts the
 * MAC's timeout, so the PHY needs its own. */
whal_Timeout g_whalPhyTimeout = {
    .timeoutTicks = 1000, /* 1s timeout */
    .GetTick = Board_GetTick,
};

/* UART */
whal_Uart g_whalUart = {
    .base = WHAL_XMC4700_USIC0_CH0_BASE,
    /* .driver: direct API mapping */
    .cfg = &(whal_Xmc4_Uart_Cfg) {
        .clockHz = BOARD_SYS_HZ,
        .baud = 115200,
        .rxSel = WHAL_XMC4_UART_DX0B,
        .timeout = &g_whalTimeout,
    },
};

/* Ethernet descriptor rings and buffers, in DSRAM1 where the ETH DMA can
 * reach them */
whal_Xmc4_Eth_Desc ethTxDescs[BOARD_ETH_TX_DESC_COUNT] __attribute__((aligned(16)));
whal_Xmc4_Eth_Desc ethRxDescs[BOARD_ETH_RX_DESC_COUNT] __attribute__((aligned(16)));
uint8_t ethTxBufs[BOARD_ETH_TX_DESC_COUNT * BOARD_ETH_TX_BUF_SIZE]
    __attribute__((aligned(4)));
uint8_t ethRxBufs[BOARD_ETH_RX_DESC_COUNT * BOARD_ETH_RX_BUF_SIZE]
    __attribute__((aligned(4)));

void Board_WaitMs(size_t ms)
{
    uint32_t startCount = g_tick;
    while ((g_tick - startCount) < ms)
        ;
}

/* PFLASH access time is 22 ns: 4 cycles at 144 MHz (XMC4700 data sheet
 * 3.3.8). */
#define BOARD_FLASH_WAIT_STATES 4

whal_Error Board_Init(void)
{
    whal_Error err;

    err = whal_Xmc4_Flash_Ext_SetWaitStates(BOARD_FLASH_WAIT_STATES);
    if (err)
        return err;

    /* 12 MHz / 2 * 48 = 288 MHz VCO, fPLL = fSYS = 288 MHz / 2 */
    err = whal_Xmc4_Clock_EnablePll(&(whal_Xmc4_Clock_PllCfg){
        .oscHz = BOARD_OSC_HZ, .ndiv = 47, .pdiv = 1, .k2div = 1,
        .sysdiv = 0,
    });
    if (err)
        return err;

    err = whal_Xmc4_Clock_EnablePeriph(WHAL_XMC4_PERIPH_USIC0);
    if (err)
        return err;

    err = whal_Xmc4_Clock_EnableEthClock();
    if (err)
        return err;

    err = whal_Xmc4_Clock_EnablePeriph(WHAL_XMC4_PERIPH_ETH0);
    if (err)
        return err;

    err = whal_Timer_Init(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Timer_Start(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Uart_Init(&g_whalUart);
    if (err)
        return err;

    /* After the UART: an unconfigured channel drives its TX pin low */
    err = whal_Gpio_Init(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Flash_Init(BOARD_FLASH_DEV);
    if (err)
        return err;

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

    err = whal_Timer_Stop(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Timer_Deinit(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Flash_Deinit(BOARD_FLASH_DEV);
    if (err)
        return err;

    err = whal_Uart_Deinit(&g_whalUart);
    if (err)
        return err;

    err = whal_Gpio_Deinit(WHAL_INTERNAL_DEV);
    if (err)
        return err;

    err = whal_Xmc4_Clock_DisablePeriph(WHAL_XMC4_PERIPH_ETH0);
    if (err)
        return err;

    err = whal_Xmc4_Clock_DisableEthClock();
    if (err)
        return err;

    err = whal_Xmc4_Clock_DisablePeriph(WHAL_XMC4_PERIPH_USIC0);
    if (err)
        return err;

    return whal_Xmc4_Clock_DisablePll();
}
