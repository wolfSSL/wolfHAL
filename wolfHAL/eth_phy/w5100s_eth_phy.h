/* w5100s_eth_phy.h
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

#ifndef WHAL_W5100S_ETH_PHY_H
#define WHAL_W5100S_ETH_PHY_H

#include <wolfHAL/eth_phy/eth_phy.h>

/*
 * @file w5100s_eth_phy.h
 * @brief Link state of the PHY inside a WIZnet W5100S.
 *
 * The internal PHY negotiates by itself from reset and is not on an MDIO
 * bus. Its state is read from the W5100S PHYSR register through the
 * w5100s_eth driver, which must be initialized first. The eth field of
 * the device is passed to that driver and may be WHAL_INTERNAL_DEV.
 */

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_W5100S_ETH_PHY_DEV initializer in wolfHAL_board.h.
 */
extern const whal_EthPhy whal_W5100s_EthPhy_Dev;

#ifndef WHAL_CFG_W5100S_ETH_PHY_DIRECT_API_MAPPING
/*
 * @brief Driver instance for the W5100S internal PHY.
 */
extern const whal_EthPhyDriver whal_W5100s_EthPhy_Driver;

/*
 * @brief No operation: autonegotiation is on from reset.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_W5100s_EthPhy_Init(whal_EthPhy *phyDev);

/*
 * @brief No operation.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_W5100s_EthPhy_Deinit(whal_EthPhy *phyDev);

/*
 * @brief Read link, speed and duplex from PHYSR.
 *
 * @param phyDev Ignored (single instance).
 * @param up     Output: 1 if link is up.
 * @param speed  Output: WHAL_ETH_SPEED_10 or WHAL_ETH_SPEED_100.
 * @param duplex Output: WHAL_ETH_DUPLEX_HALF or WHAL_ETH_DUPLEX_FULL.
 *
 * @retval WHAL_SUCCESS Link state read.
 * @retval WHAL_EINVAL  Null output pointer.
 */
whal_Error whal_W5100s_EthPhy_GetLinkState(whal_EthPhy *phyDev, uint8_t *up,
                                           uint8_t *speed, uint8_t *duplex);
#endif /* !WHAL_CFG_W5100S_ETH_PHY_DIRECT_API_MAPPING */

#endif /* WHAL_W5100S_ETH_PHY_H */
