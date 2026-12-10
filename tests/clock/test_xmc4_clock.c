/* test_xmc4_clock.c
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
#include <wolfHAL/clock/xmc4_clock.h>
#include "wolfHAL_board.h"
#include "test.h"

static whal_Error Pll(uint32_t oscHz, uint8_t ndiv, uint8_t pdiv,
                      uint8_t k2div, uint8_t sysdiv)
{
    whal_Xmc4_Clock_PllCfg cfg = {
        .oscHz = oscHz, .ndiv = ndiv, .pdiv = pdiv, .k2div = k2div,
        .sysdiv = sysdiv,
    };

    return whal_Xmc4_Clock_EnablePll(&cfg);
}

/* Every case is rejected before a register is written, so the board keeps
 * running from its own PLL setup. */
static void Test_Xmc4Clock_PllLimits(void)
{
    WHAL_ASSERT_EQ(whal_Xmc4_Clock_EnablePll(NULL), WHAL_EINVAL);
    /* Crystal: 48 MHz */
    WHAL_ASSERT_EQ(Pll(48000000, 23, 3, 1, 0), WHAL_EINVAL);
    /* Reference: 3 MHz, 20 MHz */
    WHAL_ASSERT_EQ(Pll(12000000, 95, 3, 1, 0), WHAL_EINVAL);
    WHAL_ASSERT_EQ(Pll(20000000, 13, 0, 1, 0), WHAL_EINVAL);
    /* VCO: 258 MHz, 522 MHz, 1.536 GHz */
    WHAL_ASSERT_EQ(Pll(12000000, 42, 1, 1, 0), WHAL_EINVAL);
    WHAL_ASSERT_EQ(Pll(12000000, 86, 1, 3, 0), WHAL_EINVAL);
    WHAL_ASSERT_EQ(Pll(12000000, 127, 0, 15, 0), WHAL_EINVAL);
    /* fSYS: 288 MHz, 147 MHz */
    WHAL_ASSERT_EQ(Pll(12000000, 47, 1, 0, 0), WHAL_EINVAL);
    WHAL_ASSERT_EQ(Pll(12000000, 48, 1, 0, 1), WHAL_EINVAL);
}

void whal_Test_Clock_Platform(void)
{
    WHAL_TEST_SUITE_START("clock_platform");
    WHAL_TEST(Test_Xmc4Clock_PllLimits);
    WHAL_TEST_SUITE_END();
}
