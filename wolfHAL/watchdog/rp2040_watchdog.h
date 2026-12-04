/* rp2040_watchdog.h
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

#ifndef WHAL_RP2040_WATCHDOG_H
#define WHAL_RP2040_WATCHDOG_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/watchdog/watchdog.h>

/*
 * @file rp2040_watchdog.h
 * @brief RP2040 watchdog.
 *
 * The counter is clocked by the 1 us tick (whal_Rp2040_Watchdog_Ext_EnableTick)
 * and, by erratum RP2040-E1, decrements twice per tick, so the longest
 * timeout is 0xFFFFFF / 2 us, about 8.3 s. What a timeout resets is set by
 * the board with whal_Rp2040_Clock_SetWatchdogResetScope(). The scratch
 * registers survive a watchdog reset; Ext functions reach them.
 */

#define WHAL_RP2040_WATCHDOG_MAX_US (0xFFFFFFUL / 2)

typedef struct whal_Rp2040_Watchdog_Cfg {
    uint32_t timeoutUs; /* 1 to WHAL_RP2040_WATCHDOG_MAX_US */
    uint8_t pauseDbg;   /* 1: count stops while a debugger halts a core */
} whal_Rp2040_Watchdog_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_RP2040_WATCHDOG_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Watchdog whal_Rp2040_Watchdog_Dev;

#ifndef WHAL_CFG_RP2040_WATCHDOG_DIRECT_API_MAPPING
/*
 * @brief Driver instance for the RP2040 watchdog.
 */
extern const whal_WatchdogDriver whal_Rp2040_Watchdog_Driver;

/*
 * @brief Load the timeout and start the watchdog.
 *
 * @retval WHAL_SUCCESS Running.
 * @retval WHAL_EINVAL  Timeout out of range.
 */
whal_Error whal_Rp2040_Watchdog_Init(whal_Watchdog *wdgDev);

/*
 * @brief Stop the watchdog.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Rp2040_Watchdog_Deinit(whal_Watchdog *wdgDev);

/*
 * @brief Reload the counter.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Rp2040_Watchdog_Refresh(whal_Watchdog *wdgDev);
#endif /* !WHAL_CFG_RP2040_WATCHDOG_DIRECT_API_MAPPING */

/*
 * @brief Read a watchdog scratch register (0-7). Kept across a watchdog
 * reset, cleared by power-on and RUN reset.
 *
 * @retval WHAL_SUCCESS Read.
 * @retval WHAL_EINVAL  Bad index or null value.
 */
whal_Error whal_Rp2040_Watchdog_Ext_GetScratch(whal_Watchdog *wdgDev,
                                               size_t idx, uint32_t *value);

/*
 * @brief Write a watchdog scratch register (0-7).
 *
 * Scratch 4-7 are read by the boot ROM after a watchdog reset; leave them
 * alone unless that is the intent.
 *
 * @retval WHAL_SUCCESS Written.
 * @retval WHAL_EINVAL  Bad index.
 */
whal_Error whal_Rp2040_Watchdog_Ext_SetScratch(whal_Watchdog *wdgDev,
                                               size_t idx, uint32_t value);

/*
 * @brief Start the 1 us tick that clocks TIMER and the watchdog.
 *
 * Needed by TIMER even when the watchdog itself is never enabled.
 *
 * @param clkRefHz clk_ref frequency in Hz (a whole number of MHz, at most
 *                 511 MHz).
 *
 * @retval WHAL_SUCCESS Started.
 * @retval WHAL_EINVAL  clkRefHz out of range.
 */
whal_Error whal_Rp2040_Watchdog_Ext_EnableTick(whal_Watchdog *wdgDev,
                                               uint32_t clkRefHz);

#endif /* WHAL_RP2040_WATCHDOG_H */
