/* xmc4_clock.h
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

#ifndef WHAL_XMC4_CLOCK_H
#define WHAL_XMC4_CLOCK_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>

/*
 * @file xmc4_clock.h
 * @brief Infineon XMC4000 system clock and peripheral gate/reset helpers.
 *
 * After reset the start-up software leaves the system on the internal fOFI
 * (24 MHz) with the main PLL off (XMC4700 RM 27.5). Boards call
 * whal_Xmc4_Clock_EnablePll() to run the PLL from the OSC_HP crystal, then
 * whal_Xmc4_Clock_EnablePeriph() for each peripheral they use, which
 * ungates its clock and releases its reset (RM 11.4, 11.6). Raise the flash
 * wait states before switching to a faster clock.
 */

#define WHAL_XMC4_SCU_BASE          0x50004000

/* SCU_CLK (RM 11.9.6) */
#define WHAL_XMC4_SCU_CLKSET_REG    0x604
#define WHAL_XMC4_SCU_CLKCLR_REG    0x608
#define WHAL_XMC4_SCU_CLK_ETH0CEN_Msk (1UL << 2)
#define WHAL_XMC4_SCU_SYSCLKCR_REG  0x60C
#define WHAL_XMC4_SCU_CPUCLKCR_REG  0x610
#define WHAL_XMC4_SCU_PBCLKCR_REG   0x614
#define WHAL_XMC4_SCU_CCUCLKCR_REG  0x620
#define WHAL_XMC4_SCU_CGATSTAT_REG(n) (0x640 + (n) * 0x0C)
#define WHAL_XMC4_SCU_CGATCLR_REG(n)  (0x648 + (n) * 0x0C)
#define WHAL_XMC4_SCU_CGATSET_REG(n)  (0x644 + (n) * 0x0C)

/* SCU_RESET (RM 11.9.5) */
#define WHAL_XMC4_SCU_PRSTAT_REG(n) (0x40C + (n) * 0x0C)
#define WHAL_XMC4_SCU_PRSET_REG(n)  (0x410 + (n) * 0x0C)
#define WHAL_XMC4_SCU_PRCLR_REG(n)  (0x414 + (n) * 0x0C)

/* SCU_OSC and SCU_PLL (RM 11.9.7, 11.9.8) */
#define WHAL_XMC4_SCU_OSCHPCTRL_REG 0x704
#define WHAL_XMC4_SCU_PLLSTAT_REG   0x710
#define WHAL_XMC4_SCU_PLLCON0_REG   0x714
#define WHAL_XMC4_SCU_PLLCON1_REG   0x718
#define WHAL_XMC4_SCU_PLLCON2_REG   0x71C

#define WHAL_XMC4_OSCHPCTRL_MODE_Msk     (WHAL_BITMASK(2) << 4)
#define WHAL_XMC4_OSCHPCTRL_OSCVAL_Pos   16
#define WHAL_XMC4_OSCHPCTRL_OSCVAL_Msk   (WHAL_BITMASK(4) << 16)

#define WHAL_XMC4_PLLSTAT_VCOBYST_Msk    (1UL << 0)
#define WHAL_XMC4_PLLSTAT_VCOLOCK_Msk    (1UL << 2)
#define WHAL_XMC4_PLLSTAT_PLLLV_Msk      (1UL << 7)
#define WHAL_XMC4_PLLSTAT_PLLHV_Msk      (1UL << 8)
#define WHAL_XMC4_PLLSTAT_PLLSP_Msk      (1UL << 9)
#define WHAL_XMC4_PLLSTAT_OSC_USABLE     (WHAL_XMC4_PLLSTAT_PLLLV_Msk | \
                                          WHAL_XMC4_PLLSTAT_PLLHV_Msk | \
                                          WHAL_XMC4_PLLSTAT_PLLSP_Msk)

#define WHAL_XMC4_PLLCON0_VCOBYP_Msk     (1UL << 0)
#define WHAL_XMC4_PLLCON0_VCOPWD_Msk     (1UL << 1)
#define WHAL_XMC4_PLLCON0_FINDIS_Msk     (1UL << 4)
#define WHAL_XMC4_PLLCON0_OSCDISCDIS_Msk (1UL << 6)
#define WHAL_XMC4_PLLCON0_PLLPWD_Msk     (1UL << 16)
#define WHAL_XMC4_PLLCON0_OSCRES_Msk     (1UL << 17)
#define WHAL_XMC4_PLLCON0_RESLD_Msk      (1UL << 18)
#define WHAL_XMC4_PLLCON0_FOTR_Msk       (1UL << 20)

#define WHAL_XMC4_PLLCON1_NDIV_Pos       8
#define WHAL_XMC4_PLLCON1_K2DIV_Pos      16
#define WHAL_XMC4_PLLCON1_PDIV_Pos       24

#define WHAL_XMC4_PLLCON2_PINSEL_Msk     (1UL << 0)

#define WHAL_XMC4_SYSCLKCR_SYSSEL_PLL    (1UL << 16)

/* XMC4700 clock limits (data sheet) */
#define WHAL_XMC4_FOSC_MAX               40000000UL
#define WHAL_XMC4_FREF_MIN               4000000UL
#define WHAL_XMC4_FREF_MAX               16000000UL
#define WHAL_XMC4_FVCO_MIN               260000000UL
#define WHAL_XMC4_FVCO_MAX               520000000UL
#define WHAL_XMC4_FSYS_MAX               144000000UL

/* OSC_HP watchdog reference: OSCVAL = fOSC / 2.5 MHz - 1 (RM 11.9.7) */
#define WHAL_XMC4_FOSCREF                2500000UL

/*
 * @brief Peripheral identifiers: CGAT/PR register index in bits 15:8 and
 * the bit number in bits 7:0. The clock gate and the reset of a peripheral
 * share the same index and bit (RM Table 11-3).
 */
#define WHAL_XMC4_PERIPH(idx, bit)   (((idx) << 8) | (bit))
#define WHAL_XMC4_PERIPH_USIC0       WHAL_XMC4_PERIPH(0, 11)
#define WHAL_XMC4_PERIPH_USIC1       WHAL_XMC4_PERIPH(1, 7)
#define WHAL_XMC4_PERIPH_USIC2       WHAL_XMC4_PERIPH(1, 8)
#define WHAL_XMC4_PERIPH_ETH0        WHAL_XMC4_PERIPH(2, 2)

/*
 * @brief Main PLL configuration.
 *
 * fVCO = fOSC * (ndiv + 1) / (pdiv + 1) and fPLL = fVCO / (k2div + 1), with
 * fSYS = fPLL / (sysdiv + 1). The XMC4700 runs fCPU = fSYS at 144 MHz
 * from a 12 MHz crystal with ndiv 47, pdiv 1, k2div 1 and sysdiv 0.
 */
typedef struct {
    uint32_t oscHz;   /* OSC_HP crystal frequency */
    uint8_t ndiv;
    uint8_t pdiv;
    uint8_t k2div;
    uint8_t sysdiv;
} whal_Xmc4_Clock_PllCfg;

/* About 50 us at up to 144 MHz, for the start-up delays in RM 11.8.3 */
static inline void whal_Xmc4_Clock_Delay(uint32_t loops)
{
    volatile uint32_t i;

    for (i = 0; i < loops; i++)
        ;
}

static inline void whal_Xmc4_Clock_SetK2(uint32_t pll1, uint32_t vco,
                                         uint32_t hz)
{
    uint32_t k2 = (vco / hz) - 1;

    whal_Reg32_Write(WHAL_XMC4_SCU_BASE, WHAL_XMC4_SCU_PLLCON1_REG,
                     pll1 | (k2 << WHAL_XMC4_PLLCON1_K2DIV_Pos));
    whal_Xmc4_Clock_Delay(7200);
}

/* Poll budget for each oscillator, PLL and peripheral reset wait. These
 * run before any timer is clocked, so the bound is a count; the default is
 * well over a second at the 24 MHz fOFI the chip boots on. */
#ifndef WHAL_XMC4_CLOCK_POLLS
#define WHAL_XMC4_CLOCK_POLLS 10000000UL
#endif

/* Wait until (register & mask) == value. */
static inline whal_Error whal_Xmc4_Clock_Wait(uintptr_t base, uint32_t reg,
                                              uint32_t mask, uint32_t value)
{
    uint32_t n;

    for (n = 0; n < WHAL_XMC4_CLOCK_POLLS; n++) {
        if ((whal_Reg32_Read(base, reg) & mask) == value)
            return WHAL_SUCCESS;
    }
    return WHAL_ETIMEOUT;
}

/*
 * @brief Run the system from the main PLL clocked by OSC_HP.
 *
 * The PLL first locks at a 24 MHz output, the system switches to it, and
 * the output then steps up through 48, 72, 96 and 120 MHz to the final
 * divider so the supply never sees a large load step (RM 11.8.3).
 *
 * @retval WHAL_SUCCESS The PLL is locked and selected.
 * @retval WHAL_EINVAL  Null or out-of-range configuration.
 * @retval WHAL_ETIMEOUT The crystal or the PLL never became ready.
 */
static inline whal_Error whal_Xmc4_Clock_EnablePll(
    const whal_Xmc4_Clock_PllCfg *cfg)
{
    const uintptr_t scu = WHAL_XMC4_SCU_BASE;
    uint32_t ref, vco, pll1, step;
    const uint32_t ramp[] = { 48000000UL, 72000000UL, 96000000UL,
                              120000000UL };
    size_t i;

    if (cfg == NULL || cfg->oscHz > WHAL_XMC4_FOSC_MAX || cfg->ndiv > 127 ||
        cfg->pdiv > 15 || cfg->k2div > 127) {
        return WHAL_EINVAL;
    }
    ref = cfg->oscHz / (cfg->pdiv + 1UL);
    if (ref < WHAL_XMC4_FREF_MIN || ref > WHAL_XMC4_FREF_MAX)
        return WHAL_EINVAL;
    vco = ref * (cfg->ndiv + 1UL);
    if (vco < WHAL_XMC4_FVCO_MIN || vco > WHAL_XMC4_FVCO_MAX)
        return WHAL_EINVAL;
    if ((vco / (cfg->k2div + 1UL)) / (cfg->sysdiv + 1UL) > WHAL_XMC4_FSYS_MAX)
        return WHAL_EINVAL;
    pll1 = ((uint32_t)cfg->ndiv << WHAL_XMC4_PLLCON1_NDIV_Pos) |
           ((uint32_t)cfg->pdiv << WHAL_XMC4_PLLCON1_PDIV_Pos);

    /* Factory fOFI trim, then power up the VCO and the PLL. */
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_FOTR_Msk, WHAL_XMC4_PLLCON0_FOTR_Msk);
    whal_Xmc4_Clock_Delay(2500);
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_VCOPWD_Msk |
                      WHAL_XMC4_PLLCON0_PLLPWD_Msk, 0);

    /* External crystal mode with the oscillator watchdog reference. */
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_OSCHPCTRL_REG,
                      WHAL_XMC4_OSCHPCTRL_MODE_Msk |
                      WHAL_XMC4_OSCHPCTRL_OSCVAL_Msk,
                      ((cfg->oscHz / WHAL_XMC4_FOSCREF) - 1UL) <<
                      WHAL_XMC4_OSCHPCTRL_OSCVAL_Pos);
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON2_REG,
                      WHAL_XMC4_PLLCON2_PINSEL_Msk, 0);
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_OSCRES_Msk, 0);
    if (whal_Xmc4_Clock_Wait(scu, WHAL_XMC4_SCU_PLLSTAT_REG,
                             WHAL_XMC4_PLLSTAT_OSC_USABLE,
                             WHAL_XMC4_PLLSTAT_OSC_USABLE))
        return WHAL_ETIMEOUT;

    /* Lock the VCO in bypass with a 24 MHz output. */
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_VCOBYP_Msk,
                      WHAL_XMC4_PLLCON0_VCOBYP_Msk);
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_FINDIS_Msk,
                      WHAL_XMC4_PLLCON0_FINDIS_Msk);
    whal_Reg32_Write(scu, WHAL_XMC4_SCU_PLLCON1_REG,
                     pll1 | (((vco / 24000000UL) - 1UL) <<
                             WHAL_XMC4_PLLCON1_K2DIV_Pos));
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_OSCDISCDIS_Msk,
                      WHAL_XMC4_PLLCON0_OSCDISCDIS_Msk);
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_FINDIS_Msk, 0);
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_RESLD_Msk,
                      WHAL_XMC4_PLLCON0_RESLD_Msk);
    if (whal_Xmc4_Clock_Wait(scu, WHAL_XMC4_SCU_PLLSTAT_REG,
                             WHAL_XMC4_PLLSTAT_VCOLOCK_Msk,
                             WHAL_XMC4_PLLSTAT_VCOLOCK_Msk))
        return WHAL_ETIMEOUT;
    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_VCOBYP_Msk, 0);
    if (whal_Xmc4_Clock_Wait(scu, WHAL_XMC4_SCU_PLLSTAT_REG,
                             WHAL_XMC4_PLLSTAT_VCOBYST_Msk, 0))
        return WHAL_ETIMEOUT;

    /* fSYS from the PLL; CPU, peripheral bus and CCU undivided. */
    whal_Reg32_Write(scu, WHAL_XMC4_SCU_SYSCLKCR_REG,
                     WHAL_XMC4_SYSCLKCR_SYSSEL_PLL | cfg->sysdiv);
    whal_Reg32_Write(scu, WHAL_XMC4_SCU_PBCLKCR_REG, 0);
    whal_Reg32_Write(scu, WHAL_XMC4_SCU_CPUCLKCR_REG, 0);
    whal_Reg32_Write(scu, WHAL_XMC4_SCU_CCUCLKCR_REG, 0);

    whal_Reg32_Update(scu, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_OSCDISCDIS_Msk, 0);
    for (i = 0; i < sizeof(ramp) / sizeof(ramp[0]); i++) {
        step = ramp[i];
        /* The ramp steps are fSYS; K2 sets fPLL = fSYS * (sysdiv + 1) */
        if ((vco / (cfg->k2div + 1UL)) / (cfg->sysdiv + 1UL) <= step)
            break;
        whal_Xmc4_Clock_SetK2(pll1, vco, step * (cfg->sysdiv + 1UL));
    }
    whal_Reg32_Write(scu, WHAL_XMC4_SCU_PLLCON1_REG,
                     pll1 | ((uint32_t)cfg->k2div <<
                             WHAL_XMC4_PLLCON1_K2DIV_Pos));
    whal_Xmc4_Clock_Delay(7200);

    return WHAL_SUCCESS;
}

/*
 * @brief Return the system clock to fOFI and power the PLL down.
 */
static inline whal_Error whal_Xmc4_Clock_DisablePll(void)
{
    whal_Reg32_Write(WHAL_XMC4_SCU_BASE, WHAL_XMC4_SCU_SYSCLKCR_REG, 0);
    whal_Reg32_Update(WHAL_XMC4_SCU_BASE, WHAL_XMC4_SCU_PLLCON0_REG,
                      WHAL_XMC4_PLLCON0_VCOBYP_Msk |
                      WHAL_XMC4_PLLCON0_VCOPWD_Msk |
                      WHAL_XMC4_PLLCON0_PLLPWD_Msk,
                      WHAL_XMC4_PLLCON0_VCOBYP_Msk |
                      WHAL_XMC4_PLLCON0_VCOPWD_Msk |
                      WHAL_XMC4_PLLCON0_PLLPWD_Msk);
    return WHAL_SUCCESS;
}

/*
 * @brief Ungate a peripheral clock and release its reset.
 *
 * @param periph A WHAL_XMC4_PERIPH_* identifier.
 *
 * @retval WHAL_SUCCESS  Clocked and out of reset.
 * @retval WHAL_EINVAL   Unknown peripheral.
 * @retval WHAL_ETIMEOUT The gate or the reset never released.
 */
static inline whal_Error whal_Xmc4_Clock_EnablePeriph(uint32_t periph)
{
    uint32_t idx = periph >> 8;
    uint32_t bit = 1UL << (periph & 0x1F);

    if (idx > 3)
        return WHAL_EINVAL;
    whal_Reg32_Write(WHAL_XMC4_SCU_BASE, WHAL_XMC4_SCU_CGATCLR_REG(idx), bit);
    if (whal_Xmc4_Clock_Wait(WHAL_XMC4_SCU_BASE,
                             WHAL_XMC4_SCU_CGATSTAT_REG(idx), bit, 0))
        return WHAL_ETIMEOUT;
    whal_Reg32_Write(WHAL_XMC4_SCU_BASE, WHAL_XMC4_SCU_PRCLR_REG(idx), bit);
    return whal_Xmc4_Clock_Wait(WHAL_XMC4_SCU_BASE,
                                WHAL_XMC4_SCU_PRSTAT_REG(idx), bit, 0);
}

/*
 * @brief Put a peripheral back in reset and gate its clock.
 *
 * @param periph A WHAL_XMC4_PERIPH_* identifier.
 */
static inline whal_Error whal_Xmc4_Clock_DisablePeriph(uint32_t periph)
{
    uint32_t idx = periph >> 8;
    uint32_t bit = 1UL << (periph & 0x1F);

    if (idx > 3)
        return WHAL_EINVAL;
    whal_Reg32_Write(WHAL_XMC4_SCU_BASE, WHAL_XMC4_SCU_PRSET_REG(idx), bit);
    whal_Reg32_Write(WHAL_XMC4_SCU_BASE, WHAL_XMC4_SCU_CGATSET_REG(idx), bit);
    return WHAL_SUCCESS;
}

/*
 * @brief Enable the ETH0 module clock (fETH = fSYS / 2). Also needs
 * whal_Xmc4_Clock_EnablePeriph(WHAL_XMC4_PERIPH_ETH0).
 */
static inline whal_Error whal_Xmc4_Clock_EnableEthClock(void)
{
    whal_Reg32_Write(WHAL_XMC4_SCU_BASE, WHAL_XMC4_SCU_CLKSET_REG,
                     WHAL_XMC4_SCU_CLK_ETH0CEN_Msk);
    return WHAL_SUCCESS;
}

/*
 * @brief Disable the ETH0 module clock.
 */
static inline whal_Error whal_Xmc4_Clock_DisableEthClock(void)
{
    whal_Reg32_Write(WHAL_XMC4_SCU_BASE, WHAL_XMC4_SCU_CLKCLR_REG,
                     WHAL_XMC4_SCU_CLK_ETH0CEN_Msk);
    return WHAL_SUCCESS;
}

#endif /* WHAL_XMC4_CLOCK_H */
