/* test_imx_uart.c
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
#include <wolfHAL/uart/uart.h>
#include <wolfHAL/uart/imx_uart.h>
#include <wolfHAL/platform/nxp/imx6sl.h>
#include "../test.h"

/* Runs the driver on registers in memory. Each test sets the status bits
 * it needs; with timeouts on, a model stepped on each tick completes the
 * soft reset and drains the TX FIFO. */

/* Register word index (offset / 4) */
#define URXD  (0x00 / 4)
#define UTXD  (0x40 / 4)
#define UCR1  (0x80 / 4)
#define UCR2  (0x84 / 4)
#define UCR3  (0x88 / 4)
#define UCR4  (0x8C / 4)
#define UFCR  (0x90 / 4)
#define USR1  (0x94 / 4)
#define USR2  (0x98 / 4)
#define UBIR  (0xA4 / 4)
#define UBMR  (0xA8 / 4)
#define UTS   (0xB4 / 4)
#define NREGS (0xBC / 4)

#define UCR1_UARTEN (1UL << 0)

#define UCR2_SRST (1UL << 0)
#define UCR2_RXEN (1UL << 1)
#define UCR2_TXEN (1UL << 2)
#define UCR2_IRTS (1UL << 14)

#define USR2_RDR  (1UL << 0)
#define USR2_TXDC (1UL << 3)

#define UTS_SOFTRST (1UL << 0)
#define UTS_TXFULL  (1UL << 4)

#define URXD_ERR (1UL << 14)

#define SENTINEL 0xA5A5A5A5UL

/* 80 MHz module clock / 2 = 40 MHz ref_clk, 115200 baud. */
#define REF_CLK 40000000UL
#define UBMR_115200 346

/* UCR2 after Init with 8N1 */
#define UCR2_8N1 (WHAL_IMX_UART_FORMAT_WS | UCR2_IRTS | UCR2_RXEN | \
                  UCR2_TXEN | UCR2_SRST)

static uint32_t g_regs[NREGS];

#ifndef WHAL_CFG_NO_TIMEOUT
/* Soft reset model: a write of UCR2.SRST = 0 starts it; g_rstSteps ticks
 * later SRST reads back 1, and UTS.SOFTRST clears one tick after that.
 * g_rstSteps < 0: the reset never completes (no module clock).
 * g_softrstStuck: SRST reads back but SOFTRST stays set. */
static int g_rstSteps;
static int g_softrstStuck;
static int g_rstLeft;
static int g_inReset;

/* TX model: bytes go out only with the UART and TX on; TXDC is set once
 * none are left. Stepped when g_txModel is set. */
static int g_txModel;
static uint32_t g_txLeft;
static uint32_t g_txSent;

static void Step(void)
{
    if (!g_inReset && (g_regs[UCR2] & UCR2_SRST) == 0) {
        g_inReset = 1;
        g_rstLeft = g_rstSteps;
        g_regs[UTS] |= UTS_SOFTRST;
    }
    else if (g_inReset && g_rstSteps >= 0) {
        if (g_rstLeft > 0) {
            g_rstLeft--;
        }
        else if ((g_regs[UCR2] & UCR2_SRST) == 0) {
            g_regs[UCR2] |= UCR2_SRST;
        }
        else if (!g_softrstStuck) {
            g_regs[UTS] &= ~UTS_SOFTRST;
            g_inReset = 0;
        }
    }

    if (g_txModel) {
        if (g_txLeft > 0 && (g_regs[UCR1] & UCR1_UARTEN) &&
            (g_regs[UCR2] & UCR2_TXEN)) {
            g_txLeft--;
            g_txSent++;
        }
        if (g_txLeft > 0) {
            g_regs[USR2] &= ~USR2_TXDC;
        }
        else {
            g_regs[USR2] |= USR2_TXDC;
        }
    }
}

/* Fake tick that moves on every call, so a stuck poll runs out. */
#ifdef WHAL_CFG_64BIT_TICK
static uint64_t g_fakeTick;

static uint64_t FakeTick(void)
{
    Step();
    return g_fakeTick++;
}
#else
static uint32_t g_fakeTick;

static uint32_t FakeTick(void)
{
    Step();
    return g_fakeTick++;
}
#endif

static whal_Timeout g_timeout = {
    .timeoutTicks = 8,
    .GetTick = FakeTick,
};

static whal_Timeout *timeout(void)
{
    return &g_timeout;
}
#else
static whal_Timeout *timeout(void)
{
    return NULL;
}
#endif

static whal_Imx_Uart_Cfg g_cfg;

/* Reset the register block and the config to 40 MHz ref_clk, 115200 8N1. */
static void Reset(void)
{
    size_t i;

    for (i = 0; i < NREGS; i++) {
        g_regs[i] = SENTINEL;
    }
#ifndef WHAL_CFG_NO_TIMEOUT
    g_rstSteps = 2;
    g_softrstStuck = 0;
    g_rstLeft = 0;
    g_inReset = 0;
    g_txModel = 0;
    g_txLeft = 0;
    g_txSent = 0;
#endif
    /* Out of reset and off: TX done, RX FIFO empty */
    g_regs[UCR1] = 0;
    g_regs[UCR2] = UCR2_SRST;
    g_regs[USR2] = USR2_TXDC;
    g_regs[UTS] = 0;

    memset(&g_cfg, 0, sizeof(g_cfg));
    g_cfg.rfdiv = WHAL_IMX_UART_RFDIV_2;
    g_cfg.ubir = WHAL_IMX_UART_UBIR;
    g_cfg.ubmr = WHAL_IMX_UART_UBMR(REF_CLK, 115200);
    g_cfg.format = WHAL_IMX_UART_FORMAT_8N1;
    g_cfg.timeout = timeout();
}

#define MAKE_DEV(name)                             \
    whal_Uart name = {                             \
        .base = (size_t)g_regs,                    \
        .driver = WHAL_IMX6SL_UART_DRIVER,         \
        .cfg = &g_cfg,                             \
    }

static void Test_Imx_Platform(void)
{
    WHAL_ASSERT_EQ(WHAL_IMX6SL_UART1_BASE, 0x02020000);
    WHAL_ASSERT_EQ(WHAL_IMX6SL_UART2_BASE, 0x02024000);
    WHAL_ASSERT_EQ(WHAL_IMX6SL_UART3_BASE, 0x02034000);
    WHAL_ASSERT_EQ(WHAL_IMX6SL_UART4_BASE, 0x02038000);
    WHAL_ASSERT_EQ(WHAL_IMX6SL_UART5_BASE, 0x02018000);
}

static void Test_Imx_Ubmr(void)
{
    /* baud = ref_clk / (UBMR + 1) with UBIR 15 */
    WHAL_ASSERT_EQ(WHAL_IMX_UART_UBMR(40000000, 115200), UBMR_115200);
    /* 24 MHz: 208.3 -> 208 */
    WHAL_ASSERT_EQ(WHAL_IMX_UART_UBMR(24000000, 115200), 207);
    /* 80 MHz, 230400: 347.2 -> 347 */
    WHAL_ASSERT_EQ(WHAL_IMX_UART_UBMR(80000000, 230400), 346);
    /* 40 MHz, 230400: 173.6 rounds up to 174 */
    WHAL_ASSERT_EQ(WHAL_IMX_UART_UBMR(40000000, 230400), 173);
}

static void Test_Imx_Rfdiv(void)
{
    /* UFCR RFDIV encoding */
    WHAL_ASSERT_EQ(WHAL_IMX_UART_RFDIV_6, 0);
    WHAL_ASSERT_EQ(WHAL_IMX_UART_RFDIV_5, 1);
    WHAL_ASSERT_EQ(WHAL_IMX_UART_RFDIV_4, 2);
    WHAL_ASSERT_EQ(WHAL_IMX_UART_RFDIV_3, 3);
    WHAL_ASSERT_EQ(WHAL_IMX_UART_RFDIV_2, 4);
    WHAL_ASSERT_EQ(WHAL_IMX_UART_RFDIV_1, 5);
    WHAL_ASSERT_EQ(WHAL_IMX_UART_RFDIV_7, 6);
}

static void Test_Imx_InitInvalidCfg(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);
    g_regs[UCR1] = UCR1_UARTEN;

    g_cfg.rfdiv = 7;
    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);

    g_cfg.rfdiv = WHAL_IMX_UART_RFDIV_2;
    g_cfg.ubmr = 0x10000;
    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);

    /* Faster than ref_clk / 16 */
    g_cfg.ubmr = 14;
    g_cfg.ubir = 15;
    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);

    /* Nothing was touched */
    WHAL_ASSERT_EQ(g_regs[UCR1], UCR1_UARTEN);
    WHAL_ASSERT_EQ(g_regs[UCR2], UCR2_SRST);
    WHAL_ASSERT_EQ(g_regs[UFCR], SENTINEL);
    WHAL_ASSERT_EQ(g_regs[UBIR], SENTINEL);
    WHAL_ASSERT_EQ(g_regs[UBMR], SENTINEL);
}

static void Test_Imx_Send(void)
{
    whal_Error err;
    const uint8_t a = 'A';
    const uint8_t ab[2] = { 'A', 'B' };
    const uint8_t nl = '\n';

    Reset();
    MAKE_DEV(dev);

    err = whal_Uart_Send(&dev, &a, 1);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[UTXD], 'A');

    /* The array keeps only the last byte written */
    err = whal_Uart_Send(&dev, ab, sizeof(ab));
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[UTXD], 'B');

    /* No '\n' -> "\r\n" in the driver */
    err = whal_Uart_Send(&dev, &nl, 1);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[UTXD], '\n');

    /* URXD and the control registers are not touched */
    WHAL_ASSERT_EQ(g_regs[URXD], SENTINEL);
    WHAL_ASSERT_EQ(g_regs[UCR1], 0);

    /* Zero bytes is fine */
    g_regs[UTXD] = 0;
    err = whal_Uart_Send(&dev, &a, 0);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[UTXD], 0);
}

static void Test_Imx_Recv(void)
{
    whal_Error err;
    uint8_t buf[2] = { 0, 0 };

    Reset();
    MAKE_DEV(dev);
    g_regs[USR2] = USR2_RDR | USR2_TXDC;
    /* CHARRDY (bit 15) set with the byte, as the hardware reports it */
    g_regs[URXD] = 0x8000 | 0x5A;

    err = whal_Uart_Recv(&dev, buf, 1);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(buf[0], 0x5A);

    g_regs[URXD] = 0x8000 | 0x33;
    err = whal_Uart_Recv(&dev, buf, 2);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(buf[0], 0x33);
    WHAL_ASSERT_EQ(buf[1], 0x33);
    WHAL_ASSERT_EQ(g_regs[USR1], SENTINEL);
}

static void Test_Imx_RecvError(void)
{
    whal_Error err;
    uint8_t buf[1];
    size_t bit;

    Reset();
    MAKE_DEV(dev);

    /* PRERR, BRK, FRMERR, OVRRUN are URXD bits 10..13, each with ERR */
    for (bit = 10; bit <= 13; bit++) {
        buf[0] = 0;
        g_regs[USR2] = USR2_RDR | USR2_TXDC;
        g_regs[USR1] = SENTINEL;
        g_regs[URXD] = 0x8000 | URXD_ERR | (1UL << bit) | 0x5A;

        err = whal_Uart_Recv(&dev, buf, 1);
        WHAL_ASSERT_EQ(err, WHAL_EHARDWARE);
        /* Bad byte dropped, sticky flags cleared (write 1) */
        WHAL_ASSERT_EQ(buf[0], 0);
        WHAL_ASSERT_EQ(g_regs[USR1], (1UL << 15) | (1UL << 10));
        WHAL_ASSERT_EQ(g_regs[USR2], (1UL << 1) | (1UL << 2));
    }
}

static void Test_Imx_NullArgs(void)
{
    whal_Error err;
    uint8_t b = 0;
    whal_Uart noCfg = {
        .base = (size_t)g_regs,
        .driver = &whal_Imx_Uart_Driver,
        .cfg = NULL,
    };

    Reset();
    MAKE_DEV(dev);

    err = whal_Imx_Uart_Init(NULL);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Init(&noCfg);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Deinit(NULL);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Deinit(&noCfg);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Send(NULL, &b, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Send(&noCfg, &b, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Send(&dev, NULL, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Recv(NULL, &b, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Recv(&noCfg, &b, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Recv(&dev, NULL, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);

    /* No register was touched */
    WHAL_ASSERT_EQ(g_regs[UCR1], 0);
    WHAL_ASSERT_EQ(g_regs[UCR2], UCR2_SRST);
    WHAL_ASSERT_EQ(g_regs[UTXD], SENTINEL);
}

static void Test_Imx_Async(void)
{
    whal_Error err;
    uint8_t b = 0;

    Reset();
    MAKE_DEV(dev);

    err = whal_Uart_SendAsync(&dev, &b, 1);
    WHAL_ASSERT_EQ(err, WHAL_ENOTSUP);
    err = whal_Uart_RecvAsync(&dev, &b, 1);
    WHAL_ASSERT_EQ(err, WHAL_ENOTSUP);
    err = whal_Imx_Uart_Driver.SendAsync(NULL, &b, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Driver.SendAsync(&dev, NULL, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Driver.RecvAsync(&dev, NULL, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
    err = whal_Imx_Uart_Driver.RecvAsync(NULL, &b, 1);
    WHAL_ASSERT_EQ(err, WHAL_EINVAL);
}

#ifndef WHAL_CFG_NO_TIMEOUT
/* The register values Init leaves for the default configuration. */
static void AssertInitRegs(void)
{
    WHAL_ASSERT_EQ(g_regs[UCR1], UCR1_UARTEN);
    WHAL_ASSERT_EQ(g_regs[UCR2], UCR2_8N1);
    /* RXDMUXSEL, ADNIMP, and the DSR/DCD/RI reset value */
    WHAL_ASSERT_EQ(g_regs[UCR3], 0x784);
    /* CTS trigger level 32 */
    WHAL_ASSERT_EQ(g_regs[UCR4], 0x8000);
    /* TXTL 2, RFDIV /2, RXTL 1 */
    WHAL_ASSERT_EQ(g_regs[UFCR], (2UL << 10) | (4UL << 7) | 1UL);
    WHAL_ASSERT_EQ(g_regs[UBIR], 15);
    WHAL_ASSERT_EQ(g_regs[UBMR], UBMR_115200);
}

static void Test_Imx_Init(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);

    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    AssertInitRegs();
    /* The reset completed: SOFTRST clear */
    WHAL_ASSERT_EQ(g_regs[UTS], 0);
    /* Registers the driver does not own are left alone */
    WHAL_ASSERT_EQ(g_regs[URXD], SENTINEL);
    WHAL_ASSERT_EQ(g_regs[UTXD], SENTINEL);
    WHAL_ASSERT_EQ(g_regs[USR1], SENTINEL);
}

static void Test_Imx_InitFormat(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);
    /* 8 bits, 2 stop, odd parity; bits outside the format are dropped */
    g_cfg.format = 0xFFFFFFFFUL;

    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[UCR2], WHAL_IMX_UART_FORMAT_WS |
                   WHAL_IMX_UART_FORMAT_STPB | WHAL_IMX_UART_FORMAT_PROE |
                   WHAL_IMX_UART_FORMAT_PREN | UCR2_IRTS | UCR2_RXEN |
                   UCR2_TXEN | UCR2_SRST);
}

static void Test_Imx_InitReprograms(void)
{
    whal_Error err;

    /* An earlier boot stage left the UART on with another setup: Init
     * resets it and sets it up again from the configuration. */
    Reset();
    MAKE_DEV(dev);
    g_regs[UCR1] = UCR1_UARTEN;
    g_regs[UCR2] = UCR2_SRST | UCR2_TXEN | UCR2_RXEN | (1UL << 13);
    g_regs[UCR3] = 0x700;
    g_regs[UFCR] = (5UL << 7);
    g_regs[UBIR] = 3;
    g_regs[UBMR] = 7;

    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    AssertInitRegs();
}

static void Test_Imx_InitRange(void)
{
    whal_Error err;

    /* The top of the ranges is fine */
    Reset();
    MAKE_DEV(dev);
    g_cfg.rfdiv = WHAL_IMX_UART_RFDIV_7;
    g_cfg.ubir = 0xFFFF;
    g_cfg.ubmr = 0xFFFF;

    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[UFCR], (2UL << 10) | (6UL << 7) | 1UL);
    WHAL_ASSERT_EQ(g_regs[UBIR], 0xFFFF);
    WHAL_ASSERT_EQ(g_regs[UBMR], 0xFFFF);
}

static void Test_Imx_Deinit(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);
    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);

    err = whal_Uart_Deinit(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_regs[UCR1], 0);
    /* Reset done: only SRST reads back */
    WHAL_ASSERT_EQ(g_regs[UCR2], UCR2_SRST);
    WHAL_ASSERT_EQ(g_regs[UTS], 0);
}

/* No module clock: the soft reset never completes. */
static void Test_Imx_InitResetTimeout(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);
    g_rstSteps = -1;

    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_ETIMEOUT);
    /* Off and in reset; the setup is not written */
    WHAL_ASSERT_EQ(g_regs[UCR1], 0);
    WHAL_ASSERT_EQ(g_regs[UCR2], 0);
    WHAL_ASSERT_EQ(g_regs[UFCR], SENTINEL);
    WHAL_ASSERT_EQ(g_regs[UBIR], SENTINEL);
    WHAL_ASSERT_EQ(g_regs[UBMR], SENTINEL);
}

/* SRST reads back, but UTS.SOFTRST stays set. */
static void Test_Imx_InitSoftrstTimeout(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);
    g_softrstStuck = 1;

    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(g_regs[UCR2], UCR2_SRST);
    WHAL_ASSERT_EQ(g_regs[UTS], UTS_SOFTRST);
    WHAL_ASSERT_EQ(g_regs[UBMR], SENTINEL);
}

/* An earlier stage left bytes in the TX FIFO with the UART on. */
static void Test_Imx_InitTxFifoLeft(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);
    g_regs[UCR1] = UCR1_UARTEN;
    g_regs[UCR2] = UCR2_SRST | UCR2_TXEN;
    g_txLeft = 2;
    g_txModel = 1;
    Step();

    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    /* Sent before the reset */
    WHAL_ASSERT_EQ(g_txSent, 2);
    AssertInitRegs();
}

/* UART and TX on, bytes queued that never go out: Init times out before
 * turning the UART off, and writes nothing. */
static void Test_Imx_InitTxDrainTimeout(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);
    g_regs[UCR1] = UCR1_UARTEN;
    g_regs[UCR2] = UCR2_SRST | UCR2_TXEN;
    g_regs[USR2] = 0;

    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(g_regs[UCR1], UCR1_UARTEN);
    WHAL_ASSERT_EQ(g_regs[UCR2], UCR2_SRST | UCR2_TXEN);
    WHAL_ASSERT_EQ(g_regs[UBMR], SENTINEL);
}

/* TX off: queued bytes cannot go out, so Init does not wait for them. */
static void Test_Imx_InitTxOff(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);
    g_regs[UCR1] = UCR1_UARTEN;
    g_regs[UCR2] = UCR2_SRST;
    g_regs[USR2] = 0;

    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    AssertInitRegs();
}

static void Test_Imx_DeinitTxFifoLeft(void)
{
    whal_Error err;

    Reset();
    MAKE_DEV(dev);
    err = whal_Uart_Init(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    g_txLeft = 2;
    g_txModel = 1;
    Step();

    err = whal_Uart_Deinit(&dev);
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(g_txSent, 2);
    WHAL_ASSERT_EQ(g_regs[UCR1], 0);
    WHAL_ASSERT_EQ(g_regs[UCR2], UCR2_SRST);
}

static void Test_Imx_SendTxfullTimeout(void)
{
    whal_Error err;
    const uint8_t a = 'A';

    Reset();
    MAKE_DEV(dev);
    g_regs[UTXD] = 0;
    g_regs[UTS] = UTS_TXFULL;

    err = whal_Uart_Send(&dev, &a, 1);
    WHAL_ASSERT_EQ(err, WHAL_ETIMEOUT);
    /* FIFO full: the byte was not written */
    WHAL_ASSERT_EQ(g_regs[UTXD], 0);
}

static void Test_Imx_SendDrainTimeout(void)
{
    whal_Error err;
    const uint8_t a = 'A';

    /* TXDC never sets */
    Reset();
    MAKE_DEV(dev);
    g_regs[USR2] = 0;
    err = whal_Uart_Send(&dev, &a, 1);
    WHAL_ASSERT_EQ(err, WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(g_regs[UTXD], 'A');
}

static void Test_Imx_RecvTimeout(void)
{
    whal_Error err;
    uint8_t buf[1] = { 0 };

    Reset();
    MAKE_DEV(dev);
    g_regs[URXD] = 0x8000 | 0x5A;

    err = whal_Uart_Recv(&dev, buf, 1);
    WHAL_ASSERT_EQ(err, WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(buf[0], 0);
}
#endif /* !WHAL_CFG_NO_TIMEOUT */

void whal_Test_Imx_Uart(void)
{
    WHAL_TEST_SUITE_START("imx_uart");
    WHAL_TEST(Test_Imx_Platform);
    WHAL_TEST(Test_Imx_Ubmr);
    WHAL_TEST(Test_Imx_Rfdiv);
    WHAL_TEST(Test_Imx_InitInvalidCfg);
    WHAL_TEST(Test_Imx_Send);
    WHAL_TEST(Test_Imx_Recv);
    WHAL_TEST(Test_Imx_RecvError);
    WHAL_TEST(Test_Imx_NullArgs);
    WHAL_TEST(Test_Imx_Async);
#ifndef WHAL_CFG_NO_TIMEOUT
    WHAL_TEST(Test_Imx_Init);
    WHAL_TEST(Test_Imx_InitFormat);
    WHAL_TEST(Test_Imx_InitReprograms);
    WHAL_TEST(Test_Imx_InitRange);
    WHAL_TEST(Test_Imx_Deinit);
    WHAL_TEST(Test_Imx_InitResetTimeout);
    WHAL_TEST(Test_Imx_InitSoftrstTimeout);
    WHAL_TEST(Test_Imx_InitTxFifoLeft);
    WHAL_TEST(Test_Imx_InitTxDrainTimeout);
    WHAL_TEST(Test_Imx_InitTxOff);
    WHAL_TEST(Test_Imx_DeinitTxFifoLeft);
    WHAL_TEST(Test_Imx_SendTxfullTimeout);
    WHAL_TEST(Test_Imx_SendDrainTimeout);
    WHAL_TEST(Test_Imx_RecvTimeout);
#endif
    WHAL_TEST_SUITE_END();
}
