/* psoc5lp_udb.h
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

#ifndef WHAL_PSOC5LP_UDB_H
#define WHAL_PSOC5LP_UDB_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/error.h>

/*
 * @file psoc5lp_udb.h
 * @brief PSoC 5LP UDB array configuration.
 *
 * The UDB array has no fixed function: everything placed in it (a UART,
 * SPI, PWM) comes from one PSoC Creator fitter image covering the whole
 * array and its routing. The board loads that image once with
 * whal_Psoc5lp_Udb_Load(), as a list of ranges to clear and bytes to write,
 * before the Init of any driver placed in the UDBs, and stops the array with
 * whal_Psoc5lp_Udb_Stop() once none of them is in use. Each driver then
 * starts and stops only its own UDB registers.
 */

/* UDB bank control (8-bit) */
#define WHAL_PSOC5LP_BCTL0_BANK_CTL 0x40015003
#define WHAL_PSOC5LP_BCTL1_BANK_CTL 0x40015013
#define WHAL_PSOC5LP_BANK_CTL_EN    0x02

#ifndef WHAL_PSOC5LP_REG8
#define WHAL_PSOC5LP_REG8(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#endif

typedef struct {
    uint32_t addr;
    uint16_t size;
} whal_Psoc5lp_UdbZero;

typedef struct {
    uint32_t addr;
    uint8_t val;
} whal_Psoc5lp_UdbWrite;

/*
 * @brief A fitter-placed UDB configuration.
 */
typedef struct {
    const whal_Psoc5lp_UdbZero *zero;
    size_t zeroCount;
    const whal_Psoc5lp_UdbWrite *write;
    size_t writeCount;
} whal_Psoc5lp_UdbCfg;

/*
 * @brief Stop every UDB.
 */
static inline void whal_Psoc5lp_Udb_Stop(void)
{
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_BCTL0_BANK_CTL) &=
        (uint8_t)~WHAL_PSOC5LP_BANK_CTL_EN;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_BCTL1_BANK_CTL) &=
        (uint8_t)~WHAL_PSOC5LP_BANK_CTL_EN;
}

/*
 * @brief Write a list of bytes to UDB registers.
 */
static inline void whal_Psoc5lp_Udb_Write(const whal_Psoc5lp_UdbWrite *w,
                                          size_t count)
{
    size_t i;

    for (i = 0; i < count; i++)
        WHAL_PSOC5LP_REG8(w[i].addr) = w[i].val;
}

/*
 * @brief Load the fitter image into the UDB array and start it.
 *
 * Stops the array first, since a bootloader may have left it running.
 *
 * @retval WHAL_SUCCESS UDBs configured and running.
 * @retval WHAL_EINVAL  Null configuration or list.
 */
static inline whal_Error whal_Psoc5lp_Udb_Load(const whal_Psoc5lp_UdbCfg *cfg)
{
    size_t i;
    size_t j;

    if (!cfg || (cfg->zeroCount && !cfg->zero) ||
        (cfg->writeCount && !cfg->write))
        return WHAL_EINVAL;

    whal_Psoc5lp_Udb_Stop();
    for (i = 0; i < cfg->zeroCount; i++) {
        for (j = 0; j < cfg->zero[i].size; j++)
            WHAL_PSOC5LP_REG8(cfg->zero[i].addr + j) = 0;
    }
    whal_Psoc5lp_Udb_Write(cfg->write, cfg->writeCount);

    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_BCTL0_BANK_CTL) |= WHAL_PSOC5LP_BANK_CTL_EN;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_BCTL1_BANK_CTL) |= WHAL_PSOC5LP_BANK_CTL_EN;
    return WHAL_SUCCESS;
}

#endif /* WHAL_PSOC5LP_UDB_H */
