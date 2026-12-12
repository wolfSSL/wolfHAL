/* test_xmc4_uart.c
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
#include <wolfHAL/reg.h>
#include "wolfHAL_board.h"
#include "test.h"

/* Runs the USIC ASC driver on registers in memory: the baud rate search,
 * the mode setup and the send and receive status handling. The console UART
 * is not touched. */

/* Register word index (offset / 4), XMC4700 RM USIC channel registers */
#define KSCFG  (0x0C / 4)
#define FDR    (0x10 / 4)
#define BRG    (0x14 / 4)
#define TCSR   (0x38 / 4)
#define PCR    (0x3C / 4)
#define CCR    (0x40 / 4)
#define PSR    (0x48 / 4)
#define PSCR   (0x4C / 4)
#define RBUFSR (0x50 / 4)
#define RBUF   (0x54 / 4)
#define TBUF   (0x80 / 4)
#define NREGS  (0x100 / 4)

#define KSCFG_MODEN  (1UL << 0)
#define CCR_MODE_ASC 2UL
#define TCSR_TDV     (1UL << 7)
#define PCR_RSTEN    (1UL << 16)
#define PCR_TSTEN    (1UL << 17)
#define PSR_RNS      (1UL << 4)
#define PSR_FER0     (1UL << 5)
#define PSR_FER1     (1UL << 6)
#define PSR_BUSY     (1UL << 9)
#define PSR_DLIF     (1UL << 11)
#define PSR_RIF      (1UL << 14)
#define RBUFSR_RDV0  (1UL << 13)
#define RBUFSR_RDV1  (1UL << 14)

/* 144 MHz, 115200 baud: STEP 852, PDIV 65 -> 115204 baud */
#define FDR_115200 ((2UL << 14) | 852UL)
#define BRG_115200 ((15UL << 10) | (64UL << 16))

static uint32_t g_regs[NREGS];

static whal_Xmc4_Uart_Cfg g_cfg = {
    .clockHz = 144000000,
    .baud    = 115200,
    .rxSel   = WHAL_XMC4_UART_DX0B,
    .timeout = &g_whalTimeout,
};

static whal_Uart g_dev = {
    .base = (uintptr_t)g_regs,
#ifndef WHAL_CFG_XMC4_UART_DIRECT_API_MAPPING
    .driver = WHAL_XMC4700_UART_DRIVER,
#endif
    .cfg  = &g_cfg,
};

static void Reset(uint32_t baud)
{
    memset(g_regs, 0, sizeof(g_regs));
    g_cfg.clockHz = 144000000;
    g_cfg.baud = baud;
}

static void Test_Xmc4Uart_InitRegs(void)
{
    Reset(115200);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[KSCFG] & KSCFG_MODEN, KSCFG_MODEN);
    WHAL_ASSERT_EQ(g_regs[FDR], FDR_115200);
    WHAL_ASSERT_EQ(g_regs[BRG], BRG_115200);
    WHAL_ASSERT_EQ(g_regs[CCR] & 0xF, CCR_MODE_ASC);
    /* BUSY follows the transmitter only */
    WHAL_ASSERT_EQ(g_regs[PCR] & (PCR_RSTEN | PCR_TSTEN), PCR_TSTEN);
}

/* 16x oversampling tops out just under fPERIPH / 16, and below about 9
 * baud the 10-bit PDIV runs out even at STEP 1. */
static void Test_Xmc4Uart_BaudOutOfRange(void)
{
    Reset(9000000);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_EINVAL);
    Reset(10000000);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_EINVAL);
    Reset(5);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_EINVAL);
}

/* Rates that are not a multiple of 100 are programmed exactly: 110 baud is
 * STEP 10, PDIV 799 (110.0008 baud), and 50 baud is reachable. */
static void Test_Xmc4Uart_BaudLow(void)
{
    Reset(110);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[FDR], (2UL << 14) | 10UL);
    WHAL_ASSERT_EQ(g_regs[BRG], (15UL << 10) | (798UL << 16));
    Reset(50);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    /* The largest divider: STEP 1, PDIV 1024 */
    Reset(1);
    g_cfg.clockHz = 16777216;
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[FDR], (2UL << 14) | 1UL);
    WHAL_ASSERT_EQ(g_regs[BRG], (15UL << 10) | (1023UL << 16));
    /* One more divider step is out of range */
    g_cfg.clockHz = 16793600;
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_EINVAL);
}

static void Test_Xmc4Uart_SendByte(void)
{
    uint8_t tx = 0x5A;

    Reset(115200);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, &tx, 1), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[TBUF], 0x5A);
}

/* Send is not done while a byte is buffered or still shifting out. */
static void Test_Xmc4Uart_SendWaits(void)
{
#ifdef WHAL_CFG_NO_TIMEOUT
    WHAL_SKIP();
#else
    uint8_t tx = 0x5A;

    Reset(115200);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    g_regs[PSR] = PSR_BUSY;
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, &tx, 1), WHAL_ETIMEOUT);
    g_regs[PSR] = 0;
    g_regs[TCSR] |= TCSR_TDV;
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, &tx, 1), WHAL_ETIMEOUT);
#endif
}

static void Test_Xmc4Uart_RecvByte(void)
{
    uint8_t rx = 0;

    Reset(115200);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    g_regs[RBUFSR] = RBUFSR_RDV0;
    g_regs[PSR] = PSR_RIF;
    g_regs[RBUF] = 0x5A;
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &rx, 1), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(rx, 0x5A);
}

/* A byte waiting in the second buffer stage raises no new RIF event. */
static void Test_Xmc4Uart_RecvSecondStage(void)
{
    uint8_t rx = 0;

    Reset(115200);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    g_regs[RBUFSR] = RBUFSR_RDV1;
    g_regs[PSR] = 0;
    g_regs[RBUF] = 0xA5;
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &rx, 1), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(rx, 0xA5);
}

/* Majority-decision noise is not an error; a bad stop bit or a lost byte is. */
static void Test_Xmc4Uart_RecvStatus(void)
{
    uint8_t rx = 0;

    Reset(115200);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    g_regs[RBUFSR] = RBUFSR_RDV0;
    g_regs[PSR] = PSR_RIF | PSR_RNS;
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &rx, 1), WHAL_SUCCESS);
    g_regs[PSR] = PSR_RIF | PSR_FER0;
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &rx, 1), WHAL_EHARDWARE);
    g_regs[PSR] = PSR_RIF | PSR_FER1;
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &rx, 1), WHAL_EHARDWARE);
    g_regs[PSR] = PSR_RIF | PSR_DLIF;
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &rx, 1), WHAL_EHARDWARE);
    WHAL_ASSERT_EQ(g_regs[PSCR] & PSR_DLIF, PSR_DLIF);
}

static void Test_Xmc4Uart_RecvTimeout(void)
{
#ifdef WHAL_CFG_NO_TIMEOUT
    WHAL_SKIP();
#else
    uint8_t rx = 0;

    Reset(115200);
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    /* A latched RIF event without valid data is not a byte */
    g_regs[PSR] = PSR_RIF;
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &rx, 1), WHAL_ETIMEOUT);
#endif
}

void whal_Test_Uart_Platform(void)
{
    WHAL_TEST_SUITE_START("uart_platform");
    WHAL_TEST(Test_Xmc4Uart_InitRegs);
    WHAL_TEST(Test_Xmc4Uart_BaudOutOfRange);
    WHAL_TEST(Test_Xmc4Uart_BaudLow);
    WHAL_TEST(Test_Xmc4Uart_SendByte);
    WHAL_TEST(Test_Xmc4Uart_SendWaits);
    WHAL_TEST(Test_Xmc4Uart_RecvByte);
    WHAL_TEST(Test_Xmc4Uart_RecvSecondStage);
    WHAL_TEST(Test_Xmc4Uart_RecvStatus);
    WHAL_TEST(Test_Xmc4Uart_RecvTimeout);
    WHAL_TEST_SUITE_END();
}
