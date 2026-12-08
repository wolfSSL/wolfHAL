/* rp2040_rng.c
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
#include "wolfHAL_board.h"  /* provides WHAL_CFG_RP2040_RNG_DEV initializer */
#include <wolfHAL/rng/rp2040_rng.h>
#include <wolfHAL/rng/rng.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>

/* ROSC (RP2040 datasheet 2.17.8) */
#define ROSC_STATUS_REG         0x18
#define ROSC_STATUS_ENABLED_Msk (1UL << 12)
#define ROSC_STATUS_STABLE_Msk  (1UL << 31)
#define ROSC_RANDOMBIT_REG      0x1C

#ifdef WHAL_CFG_RP2040_RNG_DIRECT_API_MAPPING
#define whal_Rp2040_Rng_Init     whal_Rng_Init
#define whal_Rp2040_Rng_Deinit   whal_Rng_Deinit
#define whal_Rp2040_Rng_Generate whal_Rng_Generate
#endif /* WHAL_CFG_RP2040_RNG_DIRECT_API_MAPPING */

const whal_Rng whal_Rp2040_Rng_Dev = WHAL_CFG_RP2040_RNG_DEV;

whal_Error whal_Rp2040_Rng_Init(whal_Rng *rngDev)
{
    const whal_Rp2040_Rng_Cfg *cfg =
        (const whal_Rp2040_Rng_Cfg *)whal_Rp2040_Rng_Dev.cfg;
    uint32_t status;

    (void)rngDev;

    if (!cfg || cfg->maxPairs == 0)
        return WHAL_EINVAL;

    status = whal_Reg32_Read(whal_Rp2040_Rng_Dev.base, ROSC_STATUS_REG);
    if ((status & (ROSC_STATUS_ENABLED_Msk | ROSC_STATUS_STABLE_Msk)) !=
        (ROSC_STATUS_ENABLED_Msk | ROSC_STATUS_STABLE_Msk)) {
        return WHAL_EHARDWARE;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Rng_Deinit(whal_Rng *rngDev)
{
    (void)rngDev;
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Rng_Generate(whal_Rng *rngDev, void *rngData,
                                    size_t rngDataSz)
{
    const whal_Rp2040_Rng_Cfg *cfg =
        (const whal_Rp2040_Rng_Cfg *)whal_Rp2040_Rng_Dev.cfg;
    uintptr_t base = whal_Rp2040_Rng_Dev.base;
    uint8_t *out = (uint8_t *)rngData;
    uint32_t a;
    uint32_t b;
    uint32_t tries;
    uint8_t v;
    int bits;

    (void)rngDev;

    if (!rngData)
        return WHAL_EINVAL;

    for (size_t i = 0; i < rngDataSz; i++) {
        v = 0;
        bits = 0;
        tries = 0;
        /* von Neumann: 01 -> 0, 10 -> 1, 00 and 11 dropped. */
        while (bits < 8) {
            if (tries++ >= cfg->maxPairs)
                return WHAL_EHARDWARE;
            a = whal_Reg32_Read(base, ROSC_RANDOMBIT_REG) & 1;
            b = whal_Reg32_Read(base, ROSC_RANDOMBIT_REG) & 1;
            if (a != b) {
                v = (uint8_t)((v << 1) | a);
                bits++;
            }
        }
        out[i] = v;
    }
    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_RP2040_RNG_DIRECT_API_MAPPING
const whal_RngDriver whal_Rp2040_Rng_Driver = {
    .Init = whal_Rp2040_Rng_Init,
    .Deinit = whal_Rp2040_Rng_Deinit,
    .Generate = whal_Rp2040_Rng_Generate,
};
#endif /* !WHAL_CFG_RP2040_RNG_DIRECT_API_MAPPING */
