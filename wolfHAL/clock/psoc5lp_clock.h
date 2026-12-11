/* psoc5lp_clock.h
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

#ifndef WHAL_PSOC5LP_CLOCK_H
#define WHAL_PSOC5LP_CLOCK_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/error.h>

/*
 * @file psoc5lp_clock.h
 * @brief PSoC 5LP master/bus clock, flash wait cycles and digital clock
 * dividers.
 *
 * After reset the CPU runs from the IMO. whal_Psoc5lp_Clock_EnablePll()
 * sets the IMO to 3 MHz with its factory trim, locks the PLL at
 * fPLL = 3 MHz * p / (q + 1), and makes the PLL the master clock, which
 * also clocks the bus and the CPU. It may be called with the PLL already
 * running (by a bootloader, say): the CPU drops back to the IMO, with the
 * flash wait cycles at their longest, until the new PLL is locked. A digital
 * clock divider (DCFGn) then derives a peripheral clock, such as a UDB
 * UART's oversampling clock, from the master clock.
 *
 * The PLL, wait cycle and flash pipeline settings are those PSoC Creator
 * generates for 24, 48, 64 and 72 MHz from the 3 MHz IMO.
 */

/* Clock distribution and fast-clock registers (8-bit) */
#define WHAL_PSOC5LP_CLKDIST_LD          0x40004001
#define WHAL_PSOC5LP_CLKDIST_MSTR0       0x40004004
#define WHAL_PSOC5LP_CLKDIST_MSTR1       0x40004005
#define WHAL_PSOC5LP_CLKDIST_BCFG0       0x40004006
#define WHAL_PSOC5LP_CLKDIST_BCFG2       0x40004008
#define WHAL_PSOC5LP_CLKDIST_DLY1        0x4000400B
#define WHAL_PSOC5LP_CLKDIST_DCFG_CFG0(n) (0x40004080 + (n) * 4)
#define WHAL_PSOC5LP_CLKDIST_DCFG_CFG1(n) (0x40004081 + (n) * 4)
#define WHAL_PSOC5LP_CLKDIST_DCFG_CFG2(n) (0x40004082 + (n) * 4)
#define WHAL_PSOC5LP_FASTCLK_IMO_CR      0x40004200
#define WHAL_PSOC5LP_FASTCLK_PLL_CFG0    0x40004220
#define WHAL_PSOC5LP_FASTCLK_PLL_CFG1    0x40004221
#define WHAL_PSOC5LP_FASTCLK_PLL_P       0x40004222
#define WHAL_PSOC5LP_FASTCLK_PLL_Q       0x40004223
#define WHAL_PSOC5LP_FASTCLK_PLL_SR      0x40004225
#define WHAL_PSOC5LP_PM_ACT_CFG0         0x400043A0
#define WHAL_PSOC5LP_PM_ACT_CFG2         0x400043A2
#define WHAL_PSOC5LP_PM_STBY_CFG0        0x400043B0
#define WHAL_PSOC5LP_IMO_TR1             0x400046A1
#define WHAL_PSOC5LP_CACHE_CC_CTL        0x40004800
#define WHAL_PSOC5LP_PANTHER_WAITPIPE    0x40080004 /* 32-bit */
/* Factory IMO trim for the 3 MHz range, in the flash ID tables */
#define WHAL_PSOC5LP_FLSHID_IMO_3MHZ     0x49000108

#define WHAL_PSOC5LP_IMO_CR_3MHZ         0x03
#define WHAL_PSOC5LP_PLL_CFG0_VAL        0x51 /* enabled, Creator loop cfg */
#define WHAL_PSOC5LP_PLL_CFG0_EN         0x01
/* Charge pump current: 2 uA, or 3 uA above 67 MHz */
#define WHAL_PSOC5LP_PLL_CFG1_2UA        0x12
#define WHAL_PSOC5LP_PLL_CFG1_3UA        0x22
#define WHAL_PSOC5LP_PLL_3UA_HZ          67000000UL
#define WHAL_PSOC5LP_PLL_SR_LOCK         0x01
#define WHAL_PSOC5LP_MSTR1_SRC_Msk       0x03 /* 0: IMO */
#define WHAL_PSOC5LP_MSTR1_SRC_PLL       0x01
#define WHAL_PSOC5LP_BCFG2_VAL           0x48
#define WHAL_PSOC5LP_LD_SYNC_EN          0x02
#define WHAL_PSOC5LP_DLY1_VAL            0x04
#define WHAL_PSOC5LP_PM_ACT_CFG0_CLKDIST 0x80
#define WHAL_PSOC5LP_PM_ACT_CFG0_UDB     0x40
#define WHAL_PSOC5LP_PM_CFG0_SPC         0x08

/* CACHE_CC_CTL: flash wait cycles in bits 7:5, instruction cache enable in
 * bit 0, write 1 to bit 2 to flush */
#define WHAL_PSOC5LP_CC_CTL_WS_Msk       0xE0
#define WHAL_PSOC5LP_CC_CTL_WS_MAX       0x60
#define WHAL_PSOC5LP_CC_CTL_CACHE_EN     0x01
#define WHAL_PSOC5LP_CC_CTL_FLUSH        0x04

/* PANTHER_WAITPIPE: bypass the flash wait pipeline, up to 50 MHz */
#define WHAL_PSOC5LP_WAITPIPE_BYPASS     0x01
#define WHAL_PSOC5LP_WAITPIPE_BYPASS_HZ  50000000UL

#define WHAL_PSOC5LP_IMO_HZ              3000000UL
/* The part's 80 MHz limit less the IMO's 1% tolerance */
#define WHAL_PSOC5LP_BUS_MAX_HZ          79000000UL
#define WHAL_PSOC5LP_PLL_LOCK_LOOPS      2000

#define WHAL_PSOC5LP_REG8(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define WHAL_PSOC5LP_REG16(a) (*(volatile uint16_t *)(uintptr_t)(a))
#define WHAL_PSOC5LP_REG32(a) (*(volatile uint32_t *)(uintptr_t)(a))

/*
 * @brief PLL and bus clock configuration: fPLL = 3 MHz * p / (q + 1) and
 * busHz = fPLL.
 */
typedef struct {
    uint32_t busHz;   /* Resulting master/bus clock, sets the wait cycles */
    uint8_t p;        /* PLL feedback divider */
    uint8_t q;        /* PLL input divider minus one */
} whal_Psoc5lp_Clock_PllCfg;

/*
 * @brief Flash wait cycles for a bus clock: up to 16, 33, 50 and 67 MHz,
 * and above.
 */
static inline uint8_t whal_Psoc5lp_Clock_WaitCycles(uint32_t hz)
{
    if (hz <= 16000000UL)
        return 0x40;
    if (hz <= 33000000UL)
        return 0x80;
    if (hz <= 50000000UL)
        return 0xC0;
    if (hz <= 67000000UL)
        return 0x00;
    return WHAL_PSOC5LP_CC_CTL_WS_MAX;
}

/*
 * @brief Set the flash wait cycles and enable the instruction cache.
 */
static inline void whal_Psoc5lp_Clock_SetWaitCycles(uint8_t ws)
{
    uint8_t cc = WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CACHE_CC_CTL);

    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CACHE_CC_CTL) =
        (uint8_t)((cc & ~WHAL_PSOC5LP_CC_CTL_WS_Msk) | ws |
                  WHAL_PSOC5LP_CC_CTL_CACHE_EN);
}

/*
 * @brief Run the master clock from the PLL.
 *
 * @param cfg PLL settings.
 *
 * @retval WHAL_SUCCESS  PLL locked and selected.
 * @retval WHAL_EINVAL   Null cfg, p or q out of range, busHz above 79 MHz,
 *                       or busHz disagrees with p and q.
 * @retval WHAL_ETIMEOUT The PLL did not lock.
 */
static inline whal_Error whal_Psoc5lp_Clock_EnablePll(
    const whal_Psoc5lp_Clock_PllCfg *cfg)
{
    uint32_t i;
    volatile uint32_t d;
    uint8_t lock = 0;

    /* The PLL input, 3 MHz / (q + 1), must be 1 to 3 MHz */
    if (cfg == NULL || cfg->p < 8 || cfg->q > 2 || cfg->busHz == 0 ||
        cfg->busHz != WHAL_PSOC5LP_IMO_HZ * cfg->p / (cfg->q + 1UL) ||
        cfg->busHz > WHAL_PSOC5LP_BUS_MAX_HZ)
        return WHAL_EINVAL;

    whal_Psoc5lp_Clock_SetWaitCycles(WHAL_PSOC5LP_CC_CTL_WS_MAX);
    WHAL_PSOC5LP_REG32(WHAL_PSOC5LP_PANTHER_WAITPIPE) &=
        ~(uint32_t)WHAL_PSOC5LP_WAITPIPE_BYPASS;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CLKDIST_MSTR1) &=
        (uint8_t)~WHAL_PSOC5LP_MSTR1_SRC_Msk;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_FASTCLK_PLL_CFG0) &=
        (uint8_t)~WHAL_PSOC5LP_PLL_CFG0_EN;

    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_FASTCLK_IMO_CR) = WHAL_PSOC5LP_IMO_CR_3MHZ;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_IMO_TR1) =
        WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_FLSHID_IMO_3MHZ);

    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_FASTCLK_PLL_P) = cfg->p;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_FASTCLK_PLL_Q) = cfg->q;
    WHAL_PSOC5LP_REG16(WHAL_PSOC5LP_FASTCLK_PLL_CFG0) =
        WHAL_PSOC5LP_PLL_CFG0_VAL |
        ((cfg->busHz > WHAL_PSOC5LP_PLL_3UA_HZ ?
          WHAL_PSOC5LP_PLL_CFG1_3UA : WHAL_PSOC5LP_PLL_CFG1_2UA) << 8);

    /* Lock must read set on two polls about 10 us apart (the CPU runs from
     * the 3 MHz IMO here) */
    for (i = 0; i < WHAL_PSOC5LP_PLL_LOCK_LOOPS && lock != 0x03; i++) {
        lock = (uint8_t)(((lock << 1) |
               (WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_FASTCLK_PLL_SR) &
                WHAL_PSOC5LP_PLL_SR_LOCK)) & 0x03);
        for (d = 0; d < 8; d++)
            ;
    }
    if (lock != 0x03)
        return WHAL_ETIMEOUT;

    WHAL_PSOC5LP_REG16(WHAL_PSOC5LP_CLKDIST_MSTR0) =
        WHAL_PSOC5LP_MSTR1_SRC_PLL << 8;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CLKDIST_MSTR0) = 0x07;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CLKDIST_BCFG0) = 0x00;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CLKDIST_BCFG2) = WHAL_PSOC5LP_BCFG2_VAL;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CLKDIST_MSTR0) = 0x00;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CLKDIST_LD) = WHAL_PSOC5LP_LD_SYNC_EN;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CLKDIST_DLY1) = WHAL_PSOC5LP_DLY1_VAL;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_PM_ACT_CFG0) |=
        WHAL_PSOC5LP_PM_ACT_CFG0_CLKDIST;

    whal_Psoc5lp_Clock_SetWaitCycles(
        whal_Psoc5lp_Clock_WaitCycles(cfg->busHz));
    if (cfg->busHz <= WHAL_PSOC5LP_WAITPIPE_BYPASS_HZ)
        WHAL_PSOC5LP_REG32(WHAL_PSOC5LP_PANTHER_WAITPIPE) |=
            WHAL_PSOC5LP_WAITPIPE_BYPASS;

    return WHAL_SUCCESS;
}

/*
 * @brief Start digital clock divider n (0-7) at the master clock / div.
 *
 * @param n      Divider index.
 * @param div    Divide ratio, 1 to 65536.
 * @param cfg2   DCFGn_CFG2 mode and source byte (0x18: master clock,
 *               resynchronized to the bus clock).
 *
 * @retval WHAL_SUCCESS Running.
 * @retval WHAL_EINVAL  Index or ratio out of range.
 */
static inline whal_Error whal_Psoc5lp_Clock_EnableDigital(uint8_t n,
                                                          uint32_t div,
                                                          uint8_t cfg2)
{
    if (n > 7 || div == 0 || div > 65536UL)
        return WHAL_EINVAL;

    WHAL_PSOC5LP_REG16(WHAL_PSOC5LP_CLKDIST_DCFG_CFG0(n)) =
        (uint16_t)(div - 1);
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_CLKDIST_DCFG_CFG2(n)) = cfg2;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_PM_ACT_CFG2) |= (uint8_t)(1U << n);
    return WHAL_SUCCESS;
}

/*
 * @brief Stop digital clock divider n.
 *
 * @retval WHAL_SUCCESS Stopped.
 * @retval WHAL_EINVAL  Index out of range.
 */
static inline whal_Error whal_Psoc5lp_Clock_DisableDigital(uint8_t n)
{
    if (n > 7)
        return WHAL_EINVAL;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_PM_ACT_CFG2) &= (uint8_t)~(1U << n);
    return WHAL_SUCCESS;
}

/*
 * @brief Power the UDB array.
 */
static inline void whal_Psoc5lp_Clock_EnableUdb(void)
{
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_PM_ACT_CFG0) |=
        WHAL_PSOC5LP_PM_ACT_CFG0_UDB;
}

/*
 * @brief Remove power from the UDB array.
 */
static inline void whal_Psoc5lp_Clock_DisableUdb(void)
{
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_PM_ACT_CFG0) &=
        (uint8_t)~WHAL_PSOC5LP_PM_ACT_CFG0_UDB;
}

/*
 * @brief Power the flash's SPC, in active and standby modes.
 */
static inline void whal_Psoc5lp_Clock_EnableSpc(void)
{
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_PM_ACT_CFG0) |= WHAL_PSOC5LP_PM_CFG0_SPC;
    WHAL_PSOC5LP_REG8(WHAL_PSOC5LP_PM_STBY_CFG0) |= WHAL_PSOC5LP_PM_CFG0_SPC;
}

#endif /* WHAL_PSOC5LP_CLOCK_H */
