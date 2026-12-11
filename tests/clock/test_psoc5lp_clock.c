/* test_psoc5lp_clock.c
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
#include <wolfHAL/wolfHAL.h>
#include <wolfHAL/clock/psoc5lp_clock.h>
#include "wolfHAL_board.h"
#include "test.h"

#define REG8(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define REG16(a) (*(volatile uint16_t *)(uintptr_t)(a))
#define REG32(a) (*(volatile uint32_t *)(uintptr_t)(a))

/* A digital divider the board leaves unused */
#define TEST_DIV 7

static whal_Error Pll(uint32_t busHz, uint8_t p, uint8_t q)
{
    return whal_Psoc5lp_Clock_EnablePll(&(whal_Psoc5lp_Clock_PllCfg){
        .busHz = busHz, .p = p, .q = q,
    });
}

static void Test_Psoc5lpClock_WaitCycles(void)
{
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_WaitCycles(16000000), 0x40);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_WaitCycles(16000001), 0x80);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_WaitCycles(33000000), 0x80);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_WaitCycles(33000001), 0xC0);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_WaitCycles(50000000), 0xC0);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_WaitCycles(50000001), 0x00);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_WaitCycles(67000000), 0x00);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_WaitCycles(67000001), 0x60);
}

/* A refused configuration leaves the running clock alone */
static void Test_Psoc5lpClock_PllInvalid(void)
{
    const uint8_t mstr = REG8(WHAL_PSOC5LP_CLKDIST_MSTR1);
    const uint8_t p = REG8(WHAL_PSOC5LP_FASTCLK_PLL_P);
    const uint8_t cc = REG8(WHAL_PSOC5LP_CACHE_CC_CTL);

    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_EnablePll(NULL), WHAL_EINVAL);
    WHAL_ASSERT_EQ(Pll(0, 24, 0), WHAL_EINVAL);
    WHAL_ASSERT_EQ(Pll(21000000, 7, 0), WHAL_EINVAL);  /* p too small */
    WHAL_ASSERT_EQ(Pll(24000000, 32, 3), WHAL_EINVAL); /* q too large */
    WHAL_ASSERT_EQ(Pll(48000000, 24, 0), WHAL_EINVAL); /* not 3 MHz * p */
    WHAL_ASSERT_EQ(Pll(81000000, 27, 0), WHAL_EINVAL); /* too fast */
    WHAL_ASSERT_EQ(REG8(WHAL_PSOC5LP_CLKDIST_MSTR1), mstr);
    WHAL_ASSERT_EQ(REG8(WHAL_PSOC5LP_FASTCLK_PLL_P), p);
    WHAL_ASSERT_EQ(REG8(WHAL_PSOC5LP_CACHE_CC_CTL), cc);
}

/* Relock at 24 MHz and back. The console runs at the wrong baud in between,
 * so assert only once the board clock is restored. */
static void Test_Psoc5lpClock_Relock(void)
{
    const uint8_t q = REG8(WHAL_PSOC5LP_FASTCLK_PLL_Q);
    const uint8_t p = REG8(WHAL_PSOC5LP_FASTCLK_PLL_P);
    const uint32_t pipe = REG32(WHAL_PSOC5LP_PANTHER_WAITPIPE);
    whal_Error slow;
    whal_Error fast;
    uint8_t slowP;
    uint8_t slowWs;
    uint32_t slowPipe;

    slow = Pll(24000000, 8, 0);
    slowP = REG8(WHAL_PSOC5LP_FASTCLK_PLL_P);
    slowWs = REG8(WHAL_PSOC5LP_CACHE_CC_CTL) & WHAL_PSOC5LP_CC_CTL_WS_Msk;
    slowPipe = REG32(WHAL_PSOC5LP_PANTHER_WAITPIPE);
    fast = Pll(BOARD_SYS_HZ, p, q);

    WHAL_ASSERT_EQ(fast, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(slow, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(slowP, 8);
    WHAL_ASSERT_EQ(slowWs, 0x80);
    WHAL_ASSERT_EQ(slowPipe & WHAL_PSOC5LP_WAITPIPE_BYPASS,
                   WHAL_PSOC5LP_WAITPIPE_BYPASS);
    WHAL_ASSERT_EQ(REG8(WHAL_PSOC5LP_CLKDIST_MSTR1) &
                   WHAL_PSOC5LP_MSTR1_SRC_Msk, WHAL_PSOC5LP_MSTR1_SRC_PLL);
    WHAL_ASSERT_EQ(REG8(WHAL_PSOC5LP_CACHE_CC_CTL) &
                   WHAL_PSOC5LP_CC_CTL_WS_Msk,
                   whal_Psoc5lp_Clock_WaitCycles(BOARD_SYS_HZ));
    WHAL_ASSERT_EQ(REG32(WHAL_PSOC5LP_PANTHER_WAITPIPE), pipe);
}

static void Test_Psoc5lpClock_Digital(void)
{
    const uint8_t act = REG8(WHAL_PSOC5LP_PM_ACT_CFG2);

    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_EnableDigital(8, 1, 0x18),
                   WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_EnableDigital(TEST_DIV, 0, 0x18),
                   WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_EnableDigital(TEST_DIV, 65537, 0x18),
                   WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_DisableDigital(8), WHAL_EINVAL);
    WHAL_ASSERT_EQ(REG8(WHAL_PSOC5LP_PM_ACT_CFG2), act);

    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_EnableDigital(TEST_DIV, 65536, 0x18),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(REG16(WHAL_PSOC5LP_CLKDIST_DCFG_CFG0(TEST_DIV)), 0xFFFF);
    WHAL_ASSERT_EQ(REG8(WHAL_PSOC5LP_CLKDIST_DCFG_CFG2(TEST_DIV)), 0x18);
    WHAL_ASSERT_EQ(REG8(WHAL_PSOC5LP_PM_ACT_CFG2), act | (1U << TEST_DIV));
    WHAL_ASSERT_EQ(whal_Psoc5lp_Clock_DisableDigital(TEST_DIV),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(REG8(WHAL_PSOC5LP_PM_ACT_CFG2), act);
}

void whal_Test_Clock_Platform(void)
{
    WHAL_TEST(Test_Psoc5lpClock_WaitCycles);
    WHAL_TEST(Test_Psoc5lpClock_PllInvalid);
    WHAL_TEST(Test_Psoc5lpClock_Relock);
    WHAL_TEST(Test_Psoc5lpClock_Digital);
}
