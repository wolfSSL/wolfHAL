/* test_xmc4_gpio.c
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
#include <wolfHAL/reg.h>
#include "wolfHAL_board.h"
#include "test.h"

/* Reads back the port registers the board's pin table programmed (XMC4700
 * RM, Ports chapter). */
#define PORT(n)        (WHAL_XMC4700_GPIO_BASE + (n) * 0x100)
#define OUT_REG        0x00
#define IOCR_REG(pin)  (0x10 + ((pin) >> 2) * 4)
#define PDR_REG(pin)   (0x40 + ((pin) >> 3) * 4)
#define PDISC_REG      0x60
#define HWSEL_REG      0x74

static uint32_t Pc(uint32_t port, uint32_t pin)
{
    return (whal_Reg32_Read(PORT(port), IOCR_REG(pin)) >>
            (3 + (pin & 3) * 8)) & 0x1F;
}

static uint32_t Pd(uint32_t port, uint32_t pin)
{
    return (whal_Reg32_Read(PORT(port), PDR_REG(pin)) >> ((pin & 7) * 4)) &
           0x7;
}

static uint32_t Hwsel(uint32_t port, uint32_t pin)
{
    return (whal_Reg32_Read(PORT(port), HWSEL_REG) >> (pin * 2)) & 0x3;
}

/* P2.0 MDIO: input in IOCR, owned by the ETH module through HWSEL = HW0 */
static void Test_Xmc4Gpio_HwSelect(void)
{
    WHAL_ASSERT_EQ(Pc(2, 0), 0);
    WHAL_ASSERT_EQ(Hwsel(2, 0), 1);
    WHAL_ASSERT_EQ(Pd(2, 0), WHAL_XMC4_GPIO_STRENGTH_STRONG_SHARP);
}

/* P1.5 USIC TX: push-pull ALT2 with the pad strength from the table;
 * P1.4 RX: input with pull-up, software controlled */
static void Test_Xmc4Gpio_AltAndInput(void)
{
    WHAL_ASSERT_EQ(Pc(1, 5), WHAL_XMC4_GPIO_MODE_ALT(2));
    WHAL_ASSERT_EQ(Pd(1, 5), WHAL_XMC4_GPIO_STRENGTH_STRONG_SOFT);
    WHAL_ASSERT_EQ(Hwsel(1, 5), 0);
    WHAL_ASSERT_EQ(Pc(1, 4), WHAL_XMC4_GPIO_MODE_INPUT_PULLUP);
    WHAL_ASSERT_EQ(Hwsel(1, 4), 0);
}

/* P15.8 REF_CLK on an analog/digital port: digital input enabled */
static void Test_Xmc4Gpio_AnalogPortDigitalIn(void)
{
    WHAL_ASSERT_EQ(Pc(15, 8), WHAL_XMC4_GPIO_MODE_INPUT);
    WHAL_ASSERT_EQ(whal_Reg32_Read(PORT(15), PDISC_REG) & (1UL << 8), 0);
    WHAL_ASSERT_EQ(whal_Reg32_Read(PORT(15), PDISC_REG) & (1UL << 9), 0);
}

/* LED1 P5.9: Set drives the OUT bit */
static void Test_Xmc4Gpio_SetDrivesOut(void)
{
    WHAL_ASSERT_EQ(whal_Gpio_Set(BOARD_GPIO_DEV, LED_PIN, 1), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Reg32_Read(PORT(5), OUT_REG) & (1UL << 9), 1UL << 9);
    WHAL_ASSERT_EQ(whal_Gpio_Set(BOARD_GPIO_DEV, LED_PIN, 0), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Reg32_Read(PORT(5), OUT_REG) & (1UL << 9), 0);
}

void whal_Test_Gpio_Platform(void)
{
    WHAL_TEST_SUITE_START("gpio_platform");
    WHAL_TEST(Test_Xmc4Gpio_HwSelect);
    WHAL_TEST(Test_Xmc4Gpio_AltAndInput);
    WHAL_TEST(Test_Xmc4Gpio_AnalogPortDigitalIn);
    WHAL_TEST(Test_Xmc4Gpio_SetDrivesOut);
    WHAL_TEST_SUITE_END();
}
