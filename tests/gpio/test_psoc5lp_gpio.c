/* test_psoc5lp_gpio.c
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
#include <string.h>
#include <wolfHAL/wolfHAL.h>
#include "wolfHAL_board.h"
#include "test.h"

/* ConfigPin on an in-memory copy of the PRTx_PCy registers (ports 0-15) */
static uint8_t g_pc[16 * 8];

static whal_Error Config(uint8_t port, uint8_t pin, uint8_t mode,
                         uint8_t init, uint8_t bypass)
{
    const whal_Psoc5lp_Gpio_PinCfg p =
        WHAL_PSOC5LP_GPIO_PIN(port, pin, mode, init, bypass);

    return whal_Psoc5lp_Gpio_Ext_ConfigPin((uintptr_t)g_pc, &p);
}

static void Test_Psoc5lpGpio_PinByte(void)
{
    memset(g_pc, 0xFF, sizeof(g_pc));
    WHAL_ASSERT_EQ(Config(2, 1, WHAL_PSOC5LP_GPIO_DM_STRONG, 0, 0),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_pc[2 * 8 + 1], 0x0C);
    /* UDB-driven SIO output, idle high */
    WHAL_ASSERT_EQ(Config(12, 7, WHAL_PSOC5LP_GPIO_DM_STRONG, 1, 1),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_pc[12 * 8 + 7], 0x8D);
    WHAL_ASSERT_EQ(Config(15, 0, WHAL_PSOC5LP_GPIO_DM_PULLUP, 1, 0),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_pc[15 * 8 + 0], 0x05);
    /* Neighbours untouched */
    WHAL_ASSERT_EQ(g_pc[2 * 8 + 0], 0xFF);
    WHAL_ASSERT_EQ(g_pc[2 * 8 + 2], 0xFF);
}

static void Test_Psoc5lpGpio_Invalid(void)
{
    memset(g_pc, 0xFF, sizeof(g_pc));
    WHAL_ASSERT_EQ(whal_Psoc5lp_Gpio_Ext_ConfigPin((uintptr_t)g_pc, NULL),
                   WHAL_EINVAL);
    WHAL_ASSERT_EQ(Config(7, 0, WHAL_PSOC5LP_GPIO_DM_STRONG, 0, 0),
                   WHAL_EINVAL);
    WHAL_ASSERT_EQ(Config(11, 0, WHAL_PSOC5LP_GPIO_DM_STRONG, 0, 0),
                   WHAL_EINVAL);
    WHAL_ASSERT_EQ(Config(2, 8, WHAL_PSOC5LP_GPIO_DM_STRONG, 0, 0),
                   WHAL_EINVAL);
    WHAL_ASSERT_EQ(Config(2, 1, 8, 0, 0), WHAL_EINVAL);
    WHAL_ASSERT_EQ(g_pc[2 * 8 + 1], 0xFF);
}

/* The LED is a strong output, so its pad state follows the data register */
static void Test_Psoc5lpGpio_LedPad(void)
{
    size_t v = 2;

    WHAL_ASSERT_EQ(whal_Gpio_Set(BOARD_GPIO_DEV, BOARD_LED_PIN, 1),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Gpio_Get(BOARD_GPIO_DEV, BOARD_LED_PIN, &v),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(v, 1);
    WHAL_ASSERT_EQ(whal_Gpio_Set(BOARD_GPIO_DEV, BOARD_LED_PIN, 0),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Gpio_Get(BOARD_GPIO_DEV, BOARD_LED_PIN, &v),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(v, 0);
    WHAL_ASSERT_EQ(whal_Gpio_Get(BOARD_GPIO_DEV, PIN_COUNT, &v),
                   WHAL_EINVAL);
}

void whal_Test_Gpio_Platform(void)
{
    WHAL_TEST(Test_Psoc5lpGpio_PinByte);
    WHAL_TEST(Test_Psoc5lpGpio_Invalid);
    WHAL_TEST(Test_Psoc5lpGpio_LedPad);
}
