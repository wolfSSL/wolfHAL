/* test_esp32c6_watchdog.c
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

#include <wolfHAL/wolfHAL.h>
#include "wolfHAL_board.h"
#include "test.h"

/* Both watchdogs are configured for a timeout of about 1 s. */
#define WDT_REFRESH_MS          3000
#define WDT_DISABLED_MS         3000

static void Test_Esp32c6Watchdog_RefreshDeinit(void)
{
    WHAL_ASSERT_EQ(whal_Watchdog_Init(BOARD_WATCHDOG_DEV), WHAL_SUCCESS);

    for (size_t i = 0; i < WDT_REFRESH_MS; i++) {
        Board_WaitMs(1);
        WHAL_ASSERT_EQ(whal_Watchdog_Refresh(BOARD_WATCHDOG_DEV), WHAL_SUCCESS);
    }

    WHAL_ASSERT_EQ(whal_Watchdog_Deinit(BOARD_WATCHDOG_DEV), WHAL_SUCCESS);
    Board_WaitMs(WDT_DISABLED_MS);
}

void whal_Test_Watchdog_Platform(void)
{
    WHAL_TEST_SUITE_START("watchdog_platform");
    WHAL_TEST(Test_Esp32c6Watchdog_RefreshDeinit);
    WHAL_TEST_SUITE_END();
}
