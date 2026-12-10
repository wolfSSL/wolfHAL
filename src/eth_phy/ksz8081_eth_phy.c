/* ksz8081_eth_phy.c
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

#include "wolfHAL_board.h"  /* provides WHAL_CFG_KSZ8081_DEV initializer */
#include <wolfHAL/eth_phy/ksz8081_eth_phy.h>
#include <wolfHAL/eth/eth.h>
#include <wolfHAL/error.h>

const whal_EthPhy whal_Ksz8081_Dev = WHAL_CFG_KSZ8081_DEV;

#define PHY_BCR       0x00  /* Basic Control Register */
#define PHY_BCR_RESET (1UL << 15)
#define PHY_BCR_ANEN  (1UL << 12)
#define PHY_BCR_PDOWN (1UL << 11)

#define PHY_BSR       0x01  /* Basic Status Register */
#define PHY_BSR_LINK  (1UL << 2)

#define PHY_CTRL1     0x1E  /* PHY Control 1: operation mode indication */
#define PHY_CTRL1_OPMODE_Msk 0x7UL
#define PHY_CTRL1_10HD  0x1UL
#define PHY_CTRL1_100HD 0x2UL
#define PHY_CTRL1_10FD  0x5UL
#define PHY_CTRL1_100FD 0x6UL

#ifdef WHAL_CFG_KSZ8081_ETH_PHY_DIRECT_API_MAPPING
#define whal_Ksz8081_Init         whal_EthPhy_Init
#define whal_Ksz8081_Deinit       whal_EthPhy_Deinit
#define whal_Ksz8081_GetLinkState whal_EthPhy_GetLinkState
#endif /* WHAL_CFG_KSZ8081_ETH_PHY_DIRECT_API_MAPPING */

whal_Error whal_Ksz8081_Init(whal_EthPhy *phyDev)
{
    const whal_Ksz8081_Cfg *cfg =
        (const whal_Ksz8081_Cfg *)whal_Ksz8081_Dev.cfg;
    uint8_t addr = whal_Ksz8081_Dev.addr;
    whal_Error err;
    uint16_t val;

    (void)phyDev;
#ifdef WHAL_CFG_NO_TIMEOUT
    (void)cfg;
#endif

    err = whal_Eth_MdioWrite(whal_Ksz8081_Dev.eth, addr, PHY_BCR,
                             PHY_BCR_RESET);
    if (err)
        return err;

    WHAL_TIMEOUT_START(cfg->timeout);
    do {
        if (WHAL_TIMEOUT_EXPIRED(cfg->timeout))
            return WHAL_ETIMEOUT;
        err = whal_Eth_MdioRead(whal_Ksz8081_Dev.eth, addr, PHY_BCR, &val);
        if (err)
            return err;
    } while (val & PHY_BCR_RESET);

    return whal_Eth_MdioWrite(whal_Ksz8081_Dev.eth, addr, PHY_BCR,
                              (val & ~PHY_BCR_PDOWN) | PHY_BCR_ANEN);
}

whal_Error whal_Ksz8081_Deinit(whal_EthPhy *phyDev)
{
    uint8_t addr = whal_Ksz8081_Dev.addr;
    whal_Error err;
    uint16_t val;

    (void)phyDev;

    err = whal_Eth_MdioRead(whal_Ksz8081_Dev.eth, addr, PHY_BCR, &val);
    if (err)
        return err;
    return whal_Eth_MdioWrite(whal_Ksz8081_Dev.eth, addr, PHY_BCR,
                              val | PHY_BCR_PDOWN);
}

whal_Error whal_Ksz8081_GetLinkState(whal_EthPhy *phyDev, uint8_t *up,
                                     uint8_t *speed, uint8_t *duplex)
{
    uint8_t addr = whal_Ksz8081_Dev.addr;
    whal_Error err;
    uint16_t bsr;
    uint16_t ctrl1;

    (void)phyDev;

    if (!up || !speed || !duplex)
        return WHAL_EINVAL;

    /* BSR link status latches low: the first read clears a stale event. */
    err = whal_Eth_MdioRead(whal_Ksz8081_Dev.eth, addr, PHY_BSR, &bsr);
    if (err)
        return err;
    err = whal_Eth_MdioRead(whal_Ksz8081_Dev.eth, addr, PHY_BSR, &bsr);
    if (err)
        return err;

    *up = 0;
    *speed = 0;
    *duplex = 0;
    if (!(bsr & PHY_BSR_LINK))
        return WHAL_SUCCESS;

    err = whal_Eth_MdioRead(whal_Ksz8081_Dev.eth, addr, PHY_CTRL1, &ctrl1);
    if (err)
        return err;
    switch (ctrl1 & PHY_CTRL1_OPMODE_Msk) {
    case PHY_CTRL1_100FD:
        *speed = 100;
        *duplex = 1;
        break;
    case PHY_CTRL1_100HD:
        *speed = 100;
        break;
    case PHY_CTRL1_10FD:
        *speed = 10;
        *duplex = 1;
        break;
    case PHY_CTRL1_10HD:
        *speed = 10;
        break;
    default:
        /* Link seen but autonegotiation not resolved yet */
        return WHAL_SUCCESS;
    }
    *up = 1;

    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_KSZ8081_ETH_PHY_DIRECT_API_MAPPING
const whal_EthPhyDriver whal_Ksz8081_Driver = {
    .Init = whal_Ksz8081_Init,
    .Deinit = whal_Ksz8081_Deinit,
    .GetLinkState = whal_Ksz8081_GetLinkState,
};
#endif /* !WHAL_CFG_KSZ8081_ETH_PHY_DIRECT_API_MAPPING */
