/* w5100s_eth_phy.c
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

#include <stdint.h>
#include "wolfHAL_board.h"  /* provides WHAL_CFG_W5100S_ETH_PHY_DEV initializer */
#include <wolfHAL/eth_phy/w5100s_eth_phy.h>
#include <wolfHAL/eth_phy/eth_phy.h>
#include <wolfHAL/eth/w5100s_eth.h>
#include <wolfHAL/error.h>

#ifdef WHAL_CFG_W5100S_ETH_PHY_DIRECT_API_MAPPING
#define whal_W5100s_EthPhy_Init         whal_EthPhy_Init
#define whal_W5100s_EthPhy_Deinit       whal_EthPhy_Deinit
#define whal_W5100s_EthPhy_GetLinkState whal_EthPhy_GetLinkState
#endif /* WHAL_CFG_W5100S_ETH_PHY_DIRECT_API_MAPPING */

const whal_EthPhy whal_W5100s_EthPhy_Dev = WHAL_CFG_W5100S_ETH_PHY_DEV;

whal_Error whal_W5100s_EthPhy_Init(whal_EthPhy *phyDev)
{
    (void)phyDev;
    return WHAL_SUCCESS;
}

whal_Error whal_W5100s_EthPhy_Deinit(whal_EthPhy *phyDev)
{
    (void)phyDev;
    return WHAL_SUCCESS;
}

whal_Error whal_W5100s_EthPhy_GetLinkState(whal_EthPhy *phyDev, uint8_t *up,
                                           uint8_t *speed, uint8_t *duplex)
{
    uint8_t physr;
    whal_Error err;

    (void)phyDev;

    if (!up || !speed || !duplex)
        return WHAL_EINVAL;

    err = whal_W5100s_Eth_Ext_GetPhyStatus(whal_W5100s_EthPhy_Dev.eth, &physr);
    if (err)
        return err;
    *up = (physr & WHAL_W5100S_ETH_PHYSR_LINK) ? 1 : 0;
    *speed = (physr & WHAL_W5100S_ETH_PHYSR_SPD10) ? WHAL_ETH_SPEED_10 :
             WHAL_ETH_SPEED_100;
    *duplex = (physr & WHAL_W5100S_ETH_PHYSR_HALF) ? WHAL_ETH_DUPLEX_HALF :
              WHAL_ETH_DUPLEX_FULL;
    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_W5100S_ETH_PHY_DIRECT_API_MAPPING
const whal_EthPhyDriver whal_W5100s_EthPhy_Driver = {
    .Init = whal_W5100s_EthPhy_Init,
    .Deinit = whal_W5100s_EthPhy_Deinit,
    .GetLinkState = whal_W5100s_EthPhy_GetLinkState,
};
#endif /* !WHAL_CFG_W5100S_ETH_PHY_DIRECT_API_MAPPING */
