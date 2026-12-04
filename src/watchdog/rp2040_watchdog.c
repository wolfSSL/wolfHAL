/* rp2040_watchdog.c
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
#include "wolfHAL_board.h"  /* provides WHAL_CFG_RP2040_WATCHDOG_DEV initializer */
#include <wolfHAL/watchdog/rp2040_watchdog.h>
#include <wolfHAL/watchdog/watchdog.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>

/* WATCHDOG (RP2040 datasheet 4.7.6) */
#define WDG_CTRL_REG            0x00
#define WDG_CTRL_ENABLE_Msk     (1UL << 30)
#define WDG_CTRL_PAUSE_DBG_Msk  (7UL << 24)  /* JTAG, DBG0, DBG1 */
#define WDG_LOAD_REG            0x04
#define WDG_SCRATCH_REG(n)      (0x0C + (n) * 4)
#define WDG_SCRATCH_COUNT       8
#define WDG_TICK_REG            0x2C
#define WDG_TICK_ENABLE_Msk     (1UL << 9)
#define WDG_TICK_CYCLES_MAX     0x1FFUL
#define ALIAS_CLR               0x3000

#ifdef WHAL_CFG_RP2040_WATCHDOG_DIRECT_API_MAPPING
#define whal_Rp2040_Watchdog_Init    whal_Watchdog_Init
#define whal_Rp2040_Watchdog_Deinit  whal_Watchdog_Deinit
#define whal_Rp2040_Watchdog_Refresh whal_Watchdog_Refresh
#endif /* WHAL_CFG_RP2040_WATCHDOG_DIRECT_API_MAPPING */

const whal_Watchdog whal_Rp2040_Watchdog_Dev = WHAL_CFG_RP2040_WATCHDOG_DEV;

#define WDG_CFG ((const whal_Rp2040_Watchdog_Cfg *)whal_Rp2040_Watchdog_Dev.cfg)

whal_Error whal_Rp2040_Watchdog_Init(whal_Watchdog *wdgDev)
{
    const whal_Rp2040_Watchdog_Cfg *cfg = WDG_CFG;
    uintptr_t base = whal_Rp2040_Watchdog_Dev.base;

    (void)wdgDev;

    if (!cfg || cfg->timeoutUs == 0 ||
        cfg->timeoutUs > WHAL_RP2040_WATCHDOG_MAX_US) {
        return WHAL_EINVAL;
    }

    whal_Reg32_Write(base, ALIAS_CLR + WDG_CTRL_REG, WDG_CTRL_ENABLE_Msk);
    whal_Reg32_Write(base, WDG_LOAD_REG, cfg->timeoutUs * 2);
    whal_Reg32_Update(base, WDG_CTRL_REG,
                      WDG_CTRL_ENABLE_Msk | WDG_CTRL_PAUSE_DBG_Msk,
                      WDG_CTRL_ENABLE_Msk |
                      (cfg->pauseDbg ? WDG_CTRL_PAUSE_DBG_Msk : 0));
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Watchdog_Deinit(whal_Watchdog *wdgDev)
{
    (void)wdgDev;
    whal_Reg32_Write(whal_Rp2040_Watchdog_Dev.base, ALIAS_CLR + WDG_CTRL_REG,
                     WDG_CTRL_ENABLE_Msk);
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Watchdog_Refresh(whal_Watchdog *wdgDev)
{
    (void)wdgDev;
    whal_Reg32_Write(whal_Rp2040_Watchdog_Dev.base, WDG_LOAD_REG,
                     WDG_CFG->timeoutUs * 2);
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Watchdog_Ext_GetScratch(whal_Watchdog *wdgDev,
                                               size_t idx, uint32_t *value)
{
    (void)wdgDev;
    if (!value || idx >= WDG_SCRATCH_COUNT)
        return WHAL_EINVAL;
    *value = whal_Reg32_Read(whal_Rp2040_Watchdog_Dev.base,
                             WDG_SCRATCH_REG(idx));
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Watchdog_Ext_SetScratch(whal_Watchdog *wdgDev,
                                               size_t idx, uint32_t value)
{
    (void)wdgDev;
    if (idx >= WDG_SCRATCH_COUNT)
        return WHAL_EINVAL;
    whal_Reg32_Write(whal_Rp2040_Watchdog_Dev.base, WDG_SCRATCH_REG(idx),
                     value);
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Watchdog_Ext_EnableTick(whal_Watchdog *wdgDev,
                                               uint32_t clkRefHz)
{
    uint32_t cycles = clkRefHz / 1000000UL;

    (void)wdgDev;
    if (cycles == 0 || cycles > WDG_TICK_CYCLES_MAX)
        return WHAL_EINVAL;
    whal_Reg32_Write(whal_Rp2040_Watchdog_Dev.base, WDG_TICK_REG,
                     WDG_TICK_ENABLE_Msk | cycles);
    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_RP2040_WATCHDOG_DIRECT_API_MAPPING
const whal_WatchdogDriver whal_Rp2040_Watchdog_Driver = {
    .Init = whal_Rp2040_Watchdog_Init,
    .Deinit = whal_Rp2040_Watchdog_Deinit,
    .Refresh = whal_Rp2040_Watchdog_Refresh,
};
#endif /* !WHAL_CFG_RP2040_WATCHDOG_DIRECT_API_MAPPING */
