/* esp32c6_rf_phy.h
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

#ifndef WHAL_ESP32C6_RF_PHY_H
#define WHAL_ESP32C6_RF_PHY_H

#include <stdint.h>
#include <wolfHAL/error.h>

/*
 * @file esp32c6_rf_phy.h
 * @brief ESP32-C6 RF PHY driver (board-level).
 *
 * The RF front end is shared by the Wi-Fi, Bluetooth and 802.15.4 radios. It
 * is brought up by Espressif's closed PHY and baseband libraries (libphy.a,
 * libbtbb.a, fetched by the board's fetch_blobs.sh).
 *
 * Before Enable the board must enable the modem clocks
 * (WHAL_ESP32C6_*_MODEM_CLK) and keep the ROM's data at the top of SRAM
 * (0x4087E610 and up) intact, as the PHY library calls ROM routines that use
 * it.
 */

/*
 * @brief Power up the RF front end.
 *
 * The first call after reset runs a full calibration, which takes a few
 * hundred milliseconds, using the PHY library's built-in init data. Calls
 * after Disable reuse that calibration.
 *
 * @param cpuFreqMhz CPU clock in MHz, for the ROM delay routines.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Esp32c6_RfPhy_Enable(uint32_t cpuFreqMhz);

/*
 * @brief Power down the RF front end and its temperature sensor. Stop every
 * radio first.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Esp32c6_RfPhy_Disable(void);

/*
 * @brief Initialize the baseband shared by Bluetooth and 802.15.4. Call after
 * Enable and before initializing either radio.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Esp32c6_RfPhy_EnableBtBb(void);

#endif /* WHAL_ESP32C6_RF_PHY_H */
