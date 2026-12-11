/* test_psoc5lp_uart.c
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
#include "udb_uart_cfg.h"
#include "test.h"

/* Runs the UDB loader and the UDB UART driver on bytes in memory: the
 * configuration lists and the status and FIFO handshakes. */

#define MEM_ZERO   0   /* 8 bytes cleared by the zero list */
#define MEM_TX_STS 16
#define MEM_TX_F   17
#define MEM_RX_STS 18
#define MEM_RX_F   19

#define BCTL0_BANK_CTL    (*(volatile uint8_t *)WHAL_PSOC5LP_BCTL0_BANK_CTL)
#define BCTL1_BANK_CTL    (*(volatile uint8_t *)WHAL_PSOC5LP_BCTL1_BANK_CTL)
#define BANK_CTL_EN       WHAL_PSOC5LP_BANK_CTL_EN

#define TX_STS_COMPLETE   0x01
#define TX_STS_FIFO_EMPTY 0x02
#define TX_STS_FIFO_FULL  0x04
#define RX_STS_STOP_ERR   0x08
#define RX_STS_OVERRUN    0x10
#define RX_STS_NOT_EMPTY  0x20

extern uint32_t Board_GetTick(void);

static uint8_t g_mem[32];

static const whal_Psoc5lp_UdbZero g_zero[] = {
    { 0, 8 },
};
static whal_Psoc5lp_UdbZero g_zeroMem[1];
static whal_Psoc5lp_UdbWrite g_writeMem[1];
static whal_Psoc5lp_UdbWrite g_startMem[1];
static whal_Psoc5lp_UdbWrite g_stopMem[1];
static whal_Psoc5lp_UdbCfg g_udb;

static whal_Timeout g_shortTimeout = {
    .timeoutTicks = 5,
    .GetTick = Board_GetTick,
};

static whal_Psoc5lp_Uart_Cfg g_cfg;

static whal_Uart g_dev = {
    .base = 0,
#ifndef WHAL_CFG_PSOC5LP_UART_DIRECT_API_MAPPING
    .driver = WHAL_PSOC5LP_UART_DRIVER,
#endif
    .cfg = &g_cfg,
};

static void Reset(void)
{
    uintptr_t m = (uintptr_t)g_mem;

    memset(g_mem, 0xFF, sizeof(g_mem));
    g_zeroMem[0].addr = (uint32_t)(m + g_zero[0].addr);
    g_zeroMem[0].size = g_zero[0].size;
    g_writeMem[0].addr = (uint32_t)(m + MEM_ZERO + 1);
    g_writeMem[0].val = 0x5A;
    g_startMem[0].addr = (uint32_t)(m + MEM_ZERO + 2);
    g_startMem[0].val = 0x11;
    g_stopMem[0].addr = (uint32_t)(m + MEM_ZERO + 3);
    g_stopMem[0].val = 0x22;
    g_udb.zero = g_zeroMem;
    g_udb.zeroCount = 1;
    g_udb.write = g_writeMem;
    g_udb.writeCount = 1;

    g_cfg.start = g_startMem;
    g_cfg.startCount = 1;
    g_cfg.stop = g_stopMem;
    g_cfg.stopCount = 1;
    g_cfg.regs.txStatus = m + MEM_TX_STS;
    g_cfg.regs.txFifo = m + MEM_TX_F;
    g_cfg.regs.rxStatus = m + MEM_RX_STS;
    g_cfg.regs.rxFifo = m + MEM_RX_F;
    g_cfg.timeout = &g_shortTimeout;
}

#ifndef WHAL_CFG_NO_TIMEOUT
static size_t g_stepReg;
static uint8_t g_stepVal;
static uint32_t g_stepCalls;

/* A tick source that writes one status value on its third call, after a
 * poll has seen the old one */
static uint32_t StepTick(void)
{
    if (++g_stepCalls == 3)
        g_mem[g_stepReg] = g_stepVal;
    return Board_GetTick();
}

static whal_Timeout g_stepTimeout = {
    .timeoutTicks = 5,
    .GetTick = StepTick,
};

static void Step(size_t reg, uint8_t first, uint8_t then)
{
    g_mem[reg] = first;
    g_stepReg = reg;
    g_stepVal = then;
    g_stepCalls = 0;
    g_cfg.timeout = &g_stepTimeout;
}
#endif

/* Clear, then the fitter bytes, with the banks stopped and then restarted.
 * Stopping the banks also stops the console UART, so reload it before
 * asserting. */
static void Test_Psoc5lpUdb_Load(void)
{
    whal_Error loadErr;
    whal_Error consoleErr;
    uint8_t run;
    uint8_t stop;

    Reset();
    loadErr = whal_Psoc5lp_Udb_Load(&g_udb);
    run = BCTL0_BANK_CTL & BCTL1_BANK_CTL & BANK_CTL_EN;
    whal_Psoc5lp_Udb_Stop();
    stop = (BCTL0_BANK_CTL | BCTL1_BANK_CTL) & BANK_CTL_EN;
    whal_Psoc5lp_Clock_DisableUdb();
    consoleErr = whal_Psoc5lp_Udb_Load(&g_udbUartCfg);
    if (consoleErr == WHAL_SUCCESS)
        consoleErr = whal_Uart_Init(BOARD_UART_DEV);
    whal_Psoc5lp_Clock_EnableUdb();

    WHAL_ASSERT_EQ(consoleErr, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(loadErr, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(run, BANK_CTL_EN);
    WHAL_ASSERT_EQ(stop, 0);
    WHAL_ASSERT_EQ(g_mem[MEM_ZERO + 0], 0x00);
    WHAL_ASSERT_EQ(g_mem[MEM_ZERO + 1], 0x5A);
    WHAL_ASSERT_EQ(g_mem[MEM_ZERO + 7], 0x00);
    WHAL_ASSERT_EQ(g_mem[MEM_ZERO + 8], 0xFF);

    WHAL_ASSERT_EQ(whal_Psoc5lp_Udb_Load(NULL), WHAL_EINVAL);
    g_udb.zero = NULL;
    WHAL_ASSERT_EQ(whal_Psoc5lp_Udb_Load(&g_udb), WHAL_EINVAL);
    Reset();
    g_udb.write = NULL;
    WHAL_ASSERT_EQ(whal_Psoc5lp_Udb_Load(&g_udb), WHAL_EINVAL);
}

/* Init writes only the start-up bytes and Deinit only the stop bytes;
 * neither stops the other UDBs */
static void Test_Psoc5lpUart_InitDeinit(void)
{
    Reset();
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_mem[MEM_ZERO + 1], 0xFF);
    WHAL_ASSERT_EQ(g_mem[MEM_ZERO + 2], 0x11);
    WHAL_ASSERT_EQ(g_mem[MEM_ZERO + 3], 0xFF);
    WHAL_ASSERT_EQ(whal_Uart_Deinit(&g_dev), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_mem[MEM_ZERO + 3], 0x22);
    WHAL_ASSERT_EQ(BCTL0_BANK_CTL & BCTL1_BANK_CTL & BANK_CTL_EN,
                   BANK_CTL_EN);
}

static void Test_Psoc5lpUart_InitInvalid(void)
{
    Reset();
    WHAL_ASSERT_EQ(whal_Uart_Init(NULL), WHAL_EINVAL);
    g_cfg.start = NULL;
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_EINVAL);
    Reset();
    g_cfg.stop = NULL;
    WHAL_ASSERT_EQ(whal_Uart_Init(&g_dev), WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Uart_Deinit(&g_dev), WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Uart_Deinit(NULL), WHAL_EINVAL);
}

static void Test_Psoc5lpUart_Send(void)
{
    Reset();
    g_mem[MEM_TX_STS] = TX_STS_FIFO_EMPTY | TX_STS_COMPLETE;
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, "Q", 1), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_mem[MEM_TX_F], 'Q');
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, "abc", 3), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_mem[MEM_TX_F], 'c');
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, "Z", 0), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_mem[MEM_TX_F], 'c');
#ifndef WHAL_CFG_NO_TIMEOUT
    g_mem[MEM_TX_F] = 0;
    g_mem[MEM_TX_STS] = TX_STS_FIFO_FULL;
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, "Q", 1), WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(g_mem[MEM_TX_F], 0);

    /* Queued, but never sent: the FIFO does not drain, then the shifter
     * does not finish */
    g_mem[MEM_TX_STS] = 0;
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, "R", 1), WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(g_mem[MEM_TX_F], 'R');
    g_mem[MEM_TX_STS] = TX_STS_FIFO_EMPTY;
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, "ST", 2), WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(g_mem[MEM_TX_F], 'S');

    /* A full FIFO that frees up */
    Step(MEM_TX_STS, TX_STS_FIFO_FULL, TX_STS_FIFO_EMPTY | TX_STS_COMPLETE);
    WHAL_ASSERT_EQ(whal_Uart_Send(&g_dev, "xyz", 3), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_mem[MEM_TX_F], 'z');
#endif
}

static void Test_Psoc5lpUart_Recv(void)
{
    uint8_t c = 0;

    Reset();
    g_mem[MEM_RX_STS] = RX_STS_NOT_EMPTY;
    g_mem[MEM_RX_F] = 'w';
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &c, 1), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(c, 'w');

    g_mem[MEM_RX_STS] = RX_STS_NOT_EMPTY | RX_STS_STOP_ERR;
    g_mem[MEM_RX_F] = 'x';
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &c, 1), WHAL_EHARDWARE);
    WHAL_ASSERT_EQ(c, 'x');
#ifndef WHAL_CFG_NO_TIMEOUT
    g_mem[MEM_RX_STS] = 0;
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &c, 1), WHAL_ETIMEOUT);

    /* An error read before the byte arrives */
    Step(MEM_RX_STS, RX_STS_OVERRUN, RX_STS_NOT_EMPTY);
    g_mem[MEM_RX_F] = 'y';
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &c, 1), WHAL_EHARDWARE);
    WHAL_ASSERT_EQ(c, 'y');

    /* An error and no byte */
    Step(MEM_RX_STS, RX_STS_OVERRUN, 0);
    WHAL_ASSERT_EQ(whal_Uart_Recv(&g_dev, &c, 1), WHAL_EHARDWARE);
#endif
}

static void Test_Psoc5lpUart_Async(void)
{
    uint8_t c;

    Reset();
    WHAL_ASSERT_EQ(whal_Uart_SendAsync(&g_dev, "Q", 1), WHAL_ENOTSUP);
    WHAL_ASSERT_EQ(whal_Uart_RecvAsync(&g_dev, &c, 1), WHAL_ENOTSUP);
}

void whal_Test_Uart_Platform(void)
{
    WHAL_TEST(Test_Psoc5lpUdb_Load);
    WHAL_TEST(Test_Psoc5lpUart_InitDeinit);
    WHAL_TEST(Test_Psoc5lpUart_InitInvalid);
    WHAL_TEST(Test_Psoc5lpUart_Send);
    WHAL_TEST(Test_Psoc5lpUart_Recv);
    WHAL_TEST(Test_Psoc5lpUart_Async);
}
