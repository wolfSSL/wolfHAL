/* test_imx6q_uart.c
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

/*
 * The i.MX UART driver on UART2 of QEMU's sabrelite machine (its i.MX UART
 * model; output goes nowhere). UART1, the console, already runs on the
 * driver. QEMU does not model loopback (UTS.LOOP), so there is no TX to RX
 * test.
 */

/* Register offsets and bits (i.MX6DQ RM, UART). */
#define UART_UCR1_REG 0x80
#define UART_UCR2_REG 0x84
#define UART_UCR3_REG 0x88
#define UART_UFCR_REG 0x90
#define UART_USR2_REG 0x98
#define UART_UBMR_REG 0xA8

#define UART_UCR1_UARTEN (1UL << 0)
#define UART_UCR2_SRST   (1UL << 0)
#define UART_UCR2_RXEN   (1UL << 1)
#define UART_UCR2_TXEN   (1UL << 2)
#define UART_UCR2_IRTS   (1UL << 14)
#define UART_UCR3_RXDMUXSEL (1UL << 2)
#define UART_USR2_TXDC   (1UL << 3)

#define TEST_BASE WHAL_IMX6Q_UART2_BASE

static whal_Imx_Uart_Cfg g_testCfg = {
    .rfdiv = WHAL_IMX_UART_RFDIV_2,
    .ubir = WHAL_IMX_UART_UBIR,
    .ubmr = WHAL_IMX_UART_UBMR(BOARD_UART_REF_HZ, BOARD_UART_BAUD),
    .format = WHAL_IMX_UART_FORMAT_8N1,
    .timeout = &g_whalTimeout,
};

static whal_Uart g_testUart = {
    .base = TEST_BASE,
    .driver = WHAL_IMX6Q_UART_DRIVER,
    .cfg = &g_testCfg,
};

static void Test_Imx6qUart_InitRegs(void)
{
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_testUart), WHAL_SUCCESS);

    WHAL_ASSERT_EQ(whal_Reg32_Read(TEST_BASE, UART_UCR1_REG),
                   UART_UCR1_UARTEN);
    WHAL_ASSERT_EQ(whal_Reg32_Read(TEST_BASE, UART_UCR2_REG),
                   WHAL_IMX_UART_FORMAT_8N1 | UART_UCR2_IRTS |
                   UART_UCR2_TXEN | UART_UCR2_RXEN | UART_UCR2_SRST);
    WHAL_ASSERT_EQ(whal_Reg32_Read(TEST_BASE, UART_UCR3_REG) &
                   UART_UCR3_RXDMUXSEL, UART_UCR3_RXDMUXSEL);
    WHAL_ASSERT_EQ((whal_Reg32_Read(TEST_BASE, UART_UFCR_REG) >> 7) & 0x7,
                   WHAL_IMX_UART_RFDIV_2);
    WHAL_ASSERT_EQ(whal_Reg32_Read(TEST_BASE, UART_UBMR_REG),
                   g_testCfg.ubmr);
}

/* Init again over a running UART: the soft reset and setup repeat. */
static void Test_Imx6qUart_Reinit(void)
{
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_testUart), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_testUart), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Reg32_Read(TEST_BASE, UART_UBMR_REG),
                   g_testCfg.ubmr);
}

static void Test_Imx6qUart_Send(void)
{
    static const uint8_t tx[] = "wolfHAL i.MX UART2";

    WHAL_ASSERT_EQ(whal_Uart_Init(&g_testUart), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_testUart, tx, sizeof(tx) - 1),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Reg32_Read(TEST_BASE, UART_USR2_REG) &
                   UART_USR2_TXDC, UART_USR2_TXDC);
}

static void Test_Imx6qUart_RecvTimeout(void)
{
#ifdef WHAL_CFG_NO_TIMEOUT
    WHAL_SKIP();
#else
    uint8_t rx = 0;

    /* Nothing arrives on UART2. */
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_testUart), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_testUart, &rx, 1), WHAL_ETIMEOUT);
#endif
}

static void Test_Imx6qUart_Deinit(void)
{
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_testUart), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Uart_Deinit(&g_testUart), WHAL_SUCCESS);

    WHAL_ASSERT_EQ(whal_Reg32_Read(TEST_BASE, UART_UCR1_REG), 0);
    /* Reset done: only SRST reads back */
    WHAL_ASSERT_EQ(whal_Reg32_Read(TEST_BASE, UART_UCR2_REG), UART_UCR2_SRST);
}

void whal_Test_Uart_Platform(void)
{
    WHAL_TEST_SUITE_START("uart_platform");
    WHAL_TEST(Test_Imx6qUart_InitRegs);
    WHAL_TEST(Test_Imx6qUart_Reinit);
    WHAL_TEST(Test_Imx6qUart_Send);
    WHAL_TEST(Test_Imx6qUart_RecvTimeout);
    WHAL_TEST(Test_Imx6qUart_Deinit);
    WHAL_TEST_SUITE_END();
}
