/* rp2040_clock.h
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

#ifndef WHAL_RP2040_CLOCK_H
#define WHAL_RP2040_CLOCK_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>

/*
 * @file rp2040_clock.h
 * @brief RP2040 clock, PLL and subsystem reset helpers.
 *
 * Boards bring up the clock tree from Board_Init: crystal oscillator,
 * PLL_SYS, clk_ref and clk_sys, clk_peri, then take the peripherals they
 * use out of reset. The RP2040 has no per-peripheral clock gates; a
 * peripheral is enabled by releasing it from reset (RP2040 datasheet
 * 2.14), so EnablePeriph/DisablePeriph drive the RESETS block.
 *
 * Every register has atomic set and clear aliases at +0x2000 and +0x3000
 * (RP2040 datasheet 2.1.2), which the helpers use for single-bit changes.
 */

#define WHAL_RP2040_CLOCKS_BASE   0x40008000
#define WHAL_RP2040_RESETS_BASE   0x4000C000
#define WHAL_RP2040_XOSC_BASE     0x40024000
#define WHAL_RP2040_PLL_SYS_BASE  0x40028000
#define WHAL_RP2040_PLL_USB_BASE  0x4002C000
#define WHAL_RP2040_PSM_BASE      0x40010000

#define WHAL_RP2040_ALIAS_SET     0x2000
#define WHAL_RP2040_ALIAS_CLR     0x3000

/* CLOCKS (datasheet 2.15.7) */
#define WHAL_RP2040_CLK_REF_CTRL_REG      0x30
#define WHAL_RP2040_CLK_REF_SELECTED_REG  0x38
#define WHAL_RP2040_CLK_SYS_CTRL_REG      0x3C
#define WHAL_RP2040_CLK_SYS_SELECTED_REG  0x44
#define WHAL_RP2040_CLK_PERI_CTRL_REG     0x48
#define WHAL_RP2040_CLK_CTRL_SRC_Msk      WHAL_BITMASK(2)
#define WHAL_RP2040_CLK_CTRL_AUXSRC_Pos   5
#define WHAL_RP2040_CLK_CTRL_AUXSRC_Msk   (WHAL_BITMASK(3) << WHAL_RP2040_CLK_CTRL_AUXSRC_Pos)
#define WHAL_RP2040_CLK_CTRL_ENABLE_Msk   (1UL << 11)

/* RESETS (datasheet 2.14.3) */
#define WHAL_RP2040_RESETS_RESET_REG      0x00
#define WHAL_RP2040_RESETS_DONE_REG       0x08

/* XOSC (datasheet 2.16.7) */
#define WHAL_RP2040_XOSC_CTRL_REG         0x00
#define WHAL_RP2040_XOSC_STATUS_REG       0x04
#define WHAL_RP2040_XOSC_STARTUP_REG      0x0C
#define WHAL_RP2040_XOSC_CTRL_ENABLE      (0xFABUL << 12)
#define WHAL_RP2040_XOSC_CTRL_DISABLE     (0xD1EUL << 12)
#define WHAL_RP2040_XOSC_CTRL_1_15MHZ     0xAA0UL
#define WHAL_RP2040_XOSC_STATUS_STABLE    (1UL << 31)

/* PLL (datasheet 2.18.4) */
#define WHAL_RP2040_PLL_CS_REG            0x00
#define WHAL_RP2040_PLL_PWR_REG           0x04
#define WHAL_RP2040_PLL_FBDIV_INT_REG     0x08
#define WHAL_RP2040_PLL_PRIM_REG          0x0C
#define WHAL_RP2040_PLL_CS_LOCK_Msk       (1UL << 31)
#define WHAL_RP2040_PLL_PWR_PD_Msk        (1UL << 0)
#define WHAL_RP2040_PLL_PWR_POSTDIVPD_Msk (1UL << 3)
#define WHAL_RP2040_PLL_PWR_VCOPD_Msk     (1UL << 5)
#define WHAL_RP2040_PLL_PRIM_POSTDIV1_Pos 16
#define WHAL_RP2040_PLL_PRIM_POSTDIV2_Pos 12

/* PSM WDSEL (datasheet 2.13.5) */
#define WHAL_RP2040_PSM_WDSEL_REG         0x08
/* Everything except the ring and crystal oscillators. */
#define WHAL_RP2040_PSM_WDSEL_ALL         0x0001FFFCUL

/*
 * @brief Subsystem reset bits (RESETS RESET register).
 */
#define WHAL_RP2040_RESET_DMA        (1UL << 2)
#define WHAL_RP2040_RESET_I2C0       (1UL << 3)
#define WHAL_RP2040_RESET_I2C1       (1UL << 4)
#define WHAL_RP2040_RESET_IO_BANK0   (1UL << 5)
#define WHAL_RP2040_RESET_PADS_BANK0 (1UL << 8)
#define WHAL_RP2040_RESET_PLL_SYS    (1UL << 12)
#define WHAL_RP2040_RESET_PLL_USB    (1UL << 13)
#define WHAL_RP2040_RESET_PWM        (1UL << 14)
#define WHAL_RP2040_RESET_SPI0       (1UL << 16)
#define WHAL_RP2040_RESET_SPI1       (1UL << 17)
#define WHAL_RP2040_RESET_TIMER      (1UL << 21)
#define WHAL_RP2040_RESET_UART0      (1UL << 22)
#define WHAL_RP2040_RESET_UART1      (1UL << 23)

/*
 * @brief clk_ref source (CLK_REF_CTRL.SRC).
 */
typedef enum {
    WHAL_RP2040_CLOCK_REF_SRC_ROSC = 0,
    WHAL_RP2040_CLOCK_REF_SRC_XOSC = 2,
} whal_Rp2040_Clock_RefSrc;

/*
 * @brief clk_sys source: clk_ref, or the auxiliary mux set to PLL_SYS.
 */
typedef enum {
    WHAL_RP2040_CLOCK_SYS_SRC_REF,
    WHAL_RP2040_CLOCK_SYS_SRC_PLL_SYS,
} whal_Rp2040_Clock_SysSrc;

/*
 * @brief clk_peri source (CLK_PERI_CTRL.AUXSRC).
 */
typedef enum {
    WHAL_RP2040_CLOCK_PERI_SRC_SYS = 0,
    WHAL_RP2040_CLOCK_PERI_SRC_PLL_SYS = 1,
    WHAL_RP2040_CLOCK_PERI_SRC_XOSC = 4,
} whal_Rp2040_Clock_PeriSrc;

/*
 * @brief PLL settings. VCO = fref / refdiv * fbdiv, which must be 750 to
 * 1600 MHz; output = VCO / (postdiv1 * postdiv2), each 1 to 7
 * (datasheet 2.18.2). 12 MHz, 1, 125, 6, 2 gives 125 MHz.
 */
typedef struct {
    uint32_t refdiv;
    uint32_t fbdiv;
    uint32_t postdiv1;
    uint32_t postdiv2;
} whal_Rp2040_Clock_PllCfg;

/* Poll budget for each oscillator, PLL, mux and reset wait. These run
 * before any timer is clocked, so the bound is a count; the default is
 * over a second on the 6 MHz ring oscillator. */
#ifndef WHAL_RP2040_CLOCK_POLLS
#define WHAL_RP2040_CLOCK_POLLS 1000000UL
#endif

/* Wait until every bit of mask is set in the register. */
static inline whal_Error whal_Rp2040_Clock_WaitSet(uintptr_t base,
                                                   uint32_t reg,
                                                   uint32_t mask)
{
    uint32_t n;

    for (n = 0; n < WHAL_RP2040_CLOCK_POLLS; n++) {
        if ((whal_Reg32_Read(base, reg) & mask) == mask)
            return WHAL_SUCCESS;
    }
    return WHAL_ETIMEOUT;
}

/*
 * @brief Take peripherals out of reset and wait until they are ready.
 *
 * @param mask WHAL_RP2040_RESET_* bits.
 *
 * @retval WHAL_SUCCESS  Done.
 * @retval WHAL_ETIMEOUT Never became ready.
 */
static inline whal_Error whal_Rp2040_Clock_EnablePeriph(uint32_t mask)
{
    whal_Reg32_Write(WHAL_RP2040_RESETS_BASE,
                     WHAL_RP2040_ALIAS_CLR + WHAL_RP2040_RESETS_RESET_REG,
                     mask);
    return whal_Rp2040_Clock_WaitSet(WHAL_RP2040_RESETS_BASE,
                                     WHAL_RP2040_RESETS_DONE_REG,
                                     mask);
}

/*
 * @brief Hold peripherals in reset.
 *
 * @param mask WHAL_RP2040_RESET_* bits.
 *
 * @retval WHAL_SUCCESS Always.
 */
static inline whal_Error whal_Rp2040_Clock_DisablePeriph(uint32_t mask)
{
    whal_Reg32_Write(WHAL_RP2040_RESETS_BASE,
                     WHAL_RP2040_ALIAS_SET + WHAL_RP2040_RESETS_RESET_REG,
                     mask);
    return WHAL_SUCCESS;
}

/*
 * @brief Start the 1-15 MHz crystal oscillator and wait until it is stable.
 *
 * @param startupDelay Startup delay in units of 256 crystal cycles
 *                     (XOSC STARTUP.DELAY); 47 is about 1 ms at 12 MHz.
 *
 * @retval WHAL_SUCCESS  Done.
 * @retval WHAL_ETIMEOUT Never became ready.
 */
static inline whal_Error whal_Rp2040_Clock_EnableXosc(uint32_t startupDelay)
{
    whal_Reg32_Write(WHAL_RP2040_XOSC_BASE, WHAL_RP2040_XOSC_STARTUP_REG,
                     startupDelay);
    whal_Reg32_Write(WHAL_RP2040_XOSC_BASE, WHAL_RP2040_XOSC_CTRL_REG,
                     WHAL_RP2040_XOSC_CTRL_ENABLE |
                     WHAL_RP2040_XOSC_CTRL_1_15MHZ);
    return whal_Rp2040_Clock_WaitSet(WHAL_RP2040_XOSC_BASE,
                                     WHAL_RP2040_XOSC_STATUS_REG,
                                     WHAL_RP2040_XOSC_STATUS_STABLE);
}

/*
 * @brief Select the clk_ref source and wait for the glitchless mux.
 *
 * @param src clk_ref source.
 *
 * @retval WHAL_SUCCESS  Done.
 * @retval WHAL_ETIMEOUT Never became ready.
 */
static inline whal_Error whal_Rp2040_Clock_SetRefClock(
    whal_Rp2040_Clock_RefSrc src)
{
    whal_Reg32_Update(WHAL_RP2040_CLOCKS_BASE, WHAL_RP2040_CLK_REF_CTRL_REG,
                      WHAL_RP2040_CLK_CTRL_SRC_Msk, (uint32_t)src);
    return whal_Rp2040_Clock_WaitSet(WHAL_RP2040_CLOCKS_BASE,
                                     WHAL_RP2040_CLK_REF_SELECTED_REG,
                                     1UL << (uint32_t)src);
}

/*
 * @brief Select the clk_sys source and wait for the glitchless mux.
 *
 * clk_sys is parked on clk_ref while the auxiliary mux changes, so it
 * never runs from a half-switched source.
 *
 * @param src clk_sys source.
 *
 * @retval WHAL_SUCCESS  Done.
 * @retval WHAL_ETIMEOUT Never became ready.
 */
static inline whal_Error whal_Rp2040_Clock_SetSysClock(
    whal_Rp2040_Clock_SysSrc src)
{
    whal_Error err;

    whal_Reg32_Write(WHAL_RP2040_CLOCKS_BASE,
                     WHAL_RP2040_ALIAS_CLR + WHAL_RP2040_CLK_SYS_CTRL_REG, 1);
    err = whal_Rp2040_Clock_WaitSet(WHAL_RP2040_CLOCKS_BASE,
                                    WHAL_RP2040_CLK_SYS_SELECTED_REG,
                                    1UL << 0);
    if (err)
        return err;
    if (src == WHAL_RP2040_CLOCK_SYS_SRC_PLL_SYS) {
        /* AUXSRC 0 is PLL_SYS. */
        whal_Reg32_Update(WHAL_RP2040_CLOCKS_BASE,
                          WHAL_RP2040_CLK_SYS_CTRL_REG,
                          WHAL_RP2040_CLK_CTRL_AUXSRC_Msk, 0);
        whal_Reg32_Write(WHAL_RP2040_CLOCKS_BASE,
                         WHAL_RP2040_ALIAS_SET + WHAL_RP2040_CLK_SYS_CTRL_REG,
                         1);
        err = whal_Rp2040_Clock_WaitSet(WHAL_RP2040_CLOCKS_BASE,
                                        WHAL_RP2040_CLK_SYS_SELECTED_REG,
                                        1UL << 1);
        if (err)
            return err;
    }
    return WHAL_SUCCESS;
}

/*
 * @brief Reset, configure and lock PLL_SYS, then enable its output.
 *
 * clk_sys must not be running from PLL_SYS when this is called.
 *
 * @param cfg PLL settings.
 *
 * @retval WHAL_SUCCESS PLL locked.
 * @retval WHAL_EINVAL  Null pointer or a divider out of range.
 * @retval WHAL_ETIMEOUT Reset or lock never completed.
 */
static inline whal_Error whal_Rp2040_Clock_EnablePllSys(
    const whal_Rp2040_Clock_PllCfg *cfg)
{
    whal_Error err;

    if (!cfg || cfg->refdiv < 1 || cfg->refdiv > 63 ||
        cfg->fbdiv < 16 || cfg->fbdiv > 320 ||
        cfg->postdiv1 < 1 || cfg->postdiv1 > 7 ||
        cfg->postdiv2 < 1 || cfg->postdiv2 > 7) {
        return WHAL_EINVAL;
    }

    (void)whal_Rp2040_Clock_DisablePeriph(WHAL_RP2040_RESET_PLL_SYS);
    err = whal_Rp2040_Clock_EnablePeriph(WHAL_RP2040_RESET_PLL_SYS);
    if (err)
        return err;

    whal_Reg32_Write(WHAL_RP2040_PLL_SYS_BASE, WHAL_RP2040_PLL_CS_REG,
                     cfg->refdiv);
    whal_Reg32_Write(WHAL_RP2040_PLL_SYS_BASE, WHAL_RP2040_PLL_FBDIV_INT_REG,
                     cfg->fbdiv);
    whal_Reg32_Write(WHAL_RP2040_PLL_SYS_BASE,
                     WHAL_RP2040_ALIAS_CLR + WHAL_RP2040_PLL_PWR_REG,
                     WHAL_RP2040_PLL_PWR_PD_Msk |
                     WHAL_RP2040_PLL_PWR_VCOPD_Msk);
    err = whal_Rp2040_Clock_WaitSet(WHAL_RP2040_PLL_SYS_BASE,
                                    WHAL_RP2040_PLL_CS_REG,
                                    WHAL_RP2040_PLL_CS_LOCK_Msk);
    if (err)
        return err;

    whal_Reg32_Write(WHAL_RP2040_PLL_SYS_BASE, WHAL_RP2040_PLL_PRIM_REG,
                     (cfg->postdiv1 << WHAL_RP2040_PLL_PRIM_POSTDIV1_Pos) |
                     (cfg->postdiv2 << WHAL_RP2040_PLL_PRIM_POSTDIV2_Pos));
    whal_Reg32_Write(WHAL_RP2040_PLL_SYS_BASE,
                     WHAL_RP2040_ALIAS_CLR + WHAL_RP2040_PLL_PWR_REG,
                     WHAL_RP2040_PLL_PWR_POSTDIVPD_Msk);
    return WHAL_SUCCESS;
}

/*
 * @brief Hold PLL_SYS in reset. clk_sys must already be off it.
 *
 * @retval WHAL_SUCCESS Always.
 */
static inline whal_Error whal_Rp2040_Clock_DisablePllSys(void)
{
    return whal_Rp2040_Clock_DisablePeriph(WHAL_RP2040_RESET_PLL_SYS);
}

/*
 * @brief Select the clk_peri source and enable it.
 *
 * The UARTs and SPIs are clocked from clk_peri.
 *
 * @param src clk_peri source.
 *
 * @retval WHAL_SUCCESS Always.
 */
static inline whal_Error whal_Rp2040_Clock_EnablePeriClock(
    whal_Rp2040_Clock_PeriSrc src)
{
    whal_Reg32_Write(WHAL_RP2040_CLOCKS_BASE, WHAL_RP2040_CLK_PERI_CTRL_REG,
                     whal_SetBits(WHAL_RP2040_CLK_CTRL_AUXSRC_Msk,
                                  WHAL_RP2040_CLK_CTRL_AUXSRC_Pos,
                                  (uint32_t)src));
    whal_Reg32_Write(WHAL_RP2040_CLOCKS_BASE,
                     WHAL_RP2040_ALIAS_SET + WHAL_RP2040_CLK_PERI_CTRL_REG,
                     WHAL_RP2040_CLK_CTRL_ENABLE_Msk);
    return WHAL_SUCCESS;
}

/*
 * @brief Stop clk_peri.
 *
 * @retval WHAL_SUCCESS Always.
 */
static inline whal_Error whal_Rp2040_Clock_DisablePeriClock(void)
{
    whal_Reg32_Write(WHAL_RP2040_CLOCKS_BASE,
                     WHAL_RP2040_ALIAS_CLR + WHAL_RP2040_CLK_PERI_CTRL_REG,
                     WHAL_RP2040_CLK_CTRL_ENABLE_Msk);
    return WHAL_SUCCESS;
}

/*
 * @brief Select what a watchdog timeout resets (PSM WDSEL).
 *
 * @param mask WHAL_RP2040_PSM_WDSEL_ALL, or 0 to reset nothing.
 *
 * @retval WHAL_SUCCESS Always.
 */
static inline whal_Error whal_Rp2040_Clock_SetWatchdogResetScope(uint32_t mask)
{
    whal_Reg32_Write(WHAL_RP2040_PSM_BASE, WHAL_RP2040_PSM_WDSEL_REG, mask);
    return WHAL_SUCCESS;
}

#endif /* WHAL_RP2040_CLOCK_H */
