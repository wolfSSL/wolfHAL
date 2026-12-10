/* ksz8081_eth_phy.h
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

#ifndef WHAL_KSZ8081_H
#define WHAL_KSZ8081_H

#include <wolfHAL/eth_phy/eth_phy.h>
#include <wolfHAL/timeout.h>

/*
 * @file ksz8081_eth_phy.h
 * @brief KSZ8081 Ethernet PHY driver.
 *
 * The KSZ8081 is a 10/100 Ethernet PHY from Microchip (formerly Micrel),
 * found on the Infineon XMC4700 Relax Kit among others. It connects to the
 * MAC via RMII and is configured over MDIO. The driver relies on the strap
 * settings for the RMII clock mode.
 */

/*
 * @brief KSZ8081 PHY configuration.
 */
typedef struct whal_Ksz8081_Cfg {
    whal_Timeout *timeout;
} whal_Ksz8081_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_KSZ8081_DEV initializer in wolfHAL_board.h.
 */
extern const whal_EthPhy whal_Ksz8081_Dev;

#ifndef WHAL_CFG_KSZ8081_ETH_PHY_DIRECT_API_MAPPING
/*
 * @brief Driver instance for KSZ8081 PHY.
 */
extern const whal_EthPhyDriver whal_Ksz8081_Driver;

/*
 * @brief Reset the PHY and enable autonegotiation. Does not wait for link.
 *
 * @param phyDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS  PHY reset and autonegotiation enabled.
 * @retval WHAL_ETIMEOUT PHY reset did not complete.
 */
whal_Error whal_Ksz8081_Init(whal_EthPhy *phyDev);

/*
 * @brief Power the PHY down (BMCR power-down bit). Init clears it again.
 *
 * @param phyDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS Deinit completed.
 */
whal_Error whal_Ksz8081_Deinit(whal_EthPhy *phyDev);

/*
 * @brief Get the link state.
 *
 * @param phyDev Ignored (single instance).
 * @param up     Output: 1 if link is up, 0 if down.
 * @param speed  Output: negotiated speed (10 or 100).
 * @param duplex Output: 1 for full duplex, 0 for half duplex.
 *
 * @retval WHAL_SUCCESS Link state read.
 * @retval WHAL_EINVAL  NULL output pointer.
 */
whal_Error whal_Ksz8081_GetLinkState(whal_EthPhy *phyDev, uint8_t *up,
                                     uint8_t *speed, uint8_t *duplex);
#endif /* !WHAL_CFG_KSZ8081_ETH_PHY_DIRECT_API_MAPPING */

#endif /* WHAL_KSZ8081_H */
