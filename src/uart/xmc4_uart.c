/* xmc4_uart.c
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
#ifdef WHAL_CFG_XMC4_UART_SINGLE_INSTANCE
#include "wolfHAL_board.h"  /* provides WHAL_CFG_XMC4_UART_DEV initializer */
#endif
#include <wolfHAL/uart/xmc4_uart.h>
#include <wolfHAL/uart/uart.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>

/* USIC channel registers (XMC4700 RM 17.11) */
#define USIC_KSCFG_REG   0x0C
#define USIC_FDR_REG     0x10
#define USIC_BRG_REG     0x14
#define USIC_DX0CR_REG   0x1C
#define USIC_SCTR_REG    0x34
#define USIC_TCSR_REG    0x38
#define USIC_PCR_REG     0x3C
#define USIC_CCR_REG     0x40
#define USIC_PSR_REG     0x48
#define USIC_PSCR_REG    0x4C
#define USIC_RBUFSR_REG  0x50
#define USIC_RBUF_REG    0x54
#define USIC_TBUF_REG    0x80

#define USIC_KSCFG_MODEN_Msk   (1UL << 0)
#define USIC_KSCFG_BPMODEN_Msk (1UL << 1)

#define USIC_FDR_DM_FRACTIONAL (2UL << 14)
#define USIC_FDR_STEP_Msk      WHAL_BITMASK(10)

#define USIC_BRG_DCTQ_Pos      10
#define USIC_BRG_PDIV_Pos      16

#define USIC_DX0CR_DSEL_Msk    WHAL_BITMASK(3)

#define USIC_SCTR_PDL_Msk      (1UL << 1)
#define USIC_SCTR_TRM_Pos      8
#define USIC_SCTR_FLE_Pos      16
#define USIC_SCTR_WLE_Pos      24

#define USIC_TCSR_TDV_Msk      (1UL << 7)
#define USIC_TCSR_TDSSM_Msk    (1UL << 8)
#define USIC_TCSR_TDEN_Pos     10

#define USIC_PCR_SMD_Msk       (1UL << 0)
#define USIC_PCR_SP_Pos        8
#define USIC_PCR_TSTEN_Msk     (1UL << 17)

#define USIC_CCR_MODE_ASC      2UL
#define USIC_CCR_MODE_Msk      WHAL_BITMASK(4)

/* ASC-mode PSR: bit 3 is COL and bit 4 is RNS; the stop-bit errors follow */
#define USIC_PSR_FER0_Msk      (1UL << 5)
#define USIC_PSR_FER1_Msk      (1UL << 6)
#define USIC_PSR_BUSY_Msk      (1UL << 9)
#define USIC_PSR_DLIF_Msk      (1UL << 11)
#define USIC_PSR_TBIF_Msk      (1UL << 13)
#define USIC_PSR_RIF_Msk       (1UL << 14)
#define USIC_PSR_AIF_Msk       (1UL << 15)

#define USIC_RBUFSR_RDV0_Msk   (1UL << 13)
#define USIC_RBUFSR_RDV1_Msk   (1UL << 14)

#define UART_OVERSAMPLING      16UL
#define UART_DATA_BITS         8UL

#ifdef WHAL_CFG_XMC4_UART_DIRECT_API_MAPPING
#define whal_Xmc4_Uart_Init      whal_Uart_Init
#define whal_Xmc4_Uart_Deinit    whal_Uart_Deinit
#define whal_Xmc4_Uart_Send      whal_Uart_Send
#define whal_Xmc4_Uart_Recv      whal_Uart_Recv
#define whal_Xmc4_Uart_SendAsync whal_Uart_SendAsync
#define whal_Xmc4_Uart_RecvAsync whal_Uart_RecvAsync
#endif /* WHAL_CFG_XMC4_UART_DIRECT_API_MAPPING */

#ifdef WHAL_CFG_XMC4_UART_SINGLE_INSTANCE
const whal_Uart whal_Xmc4_Uart_Dev = WHAL_CFG_XMC4_UART_DEV;
#define XMC4_UART_DEV(dev) ((void)(dev), &whal_Xmc4_Uart_Dev)
#else
#define XMC4_UART_DEV(dev) (dev)
#endif

/* a * b / d for 32-bit operands and a quotient below 2^32, without the
 * libgcc 64-bit division helper (the drivers build -nostdlib). */
static uint32_t whal_Xmc4_Uart_MulDiv(uint32_t a, uint32_t b, uint32_t d)
{
    uint64_t n = (uint64_t)a * b;
    uint64_t r = 0;
    uint32_t q = 0;
    int i;

    for (i = 0; i < 64; i++) {
        r = (r << 1) | (n >> 63);
        n <<= 1;
        q <<= 1;
        if (r >= d) {
            r -= d;
            q |= 1;
        }
    }
    return q;
}

/*
 * Fractional divider search (RM USIC chapter, fFD = fPERIPH * STEP / 1024
 * and the baud rate = fFD / ((PDIV + 1) * (DCTQ + 1))): pick the STEP whose
 * prescaler PDIV leaves the smallest fractional remainder.
 */
static whal_Error whal_Xmc4_Uart_SetBaud(uintptr_t base, uint32_t clockHz,
                                         uint32_t baud)
{
    uint32_t div = baud * UART_OVERSAMPLING;
    uint32_t step, pdiv, stepBest = 0, pdivBest = 0, fracBest = 0x3FF;

    if (baud == 0 || baud > clockHz / UART_OVERSAMPLING)
        return WHAL_EINVAL;
    /* Even STEP 1 needs a prescaler above the 10-bit PDIV */
    if (clockHz / div >= (1025UL << 10))
        return WHAL_EINVAL;
    for (step = 1023; step > 0; step--) {
        pdiv = whal_Xmc4_Uart_MulDiv(clockHz, step, div);
        if ((pdiv >> 10) <= 1024 && (pdiv >> 10) > 0 &&
            (pdiv & 0x3FF) < fracBest) {
            fracBest = pdiv & 0x3FF;
            pdivBest = pdiv >> 10;
            stepBest = step;
        }
    }
    if (pdivBest == 0)
        return WHAL_EINVAL;
    whal_Reg32_Write(base, USIC_FDR_REG,
                     USIC_FDR_DM_FRACTIONAL | (stepBest & USIC_FDR_STEP_Msk));
    whal_Reg32_Write(base, USIC_BRG_REG,
                     ((UART_OVERSAMPLING - 1) << USIC_BRG_DCTQ_Pos) |
                     ((pdivBest - 1) << USIC_BRG_PDIV_Pos));
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Uart_Init(whal_Uart *uartDev)
{
    const whal_Uart *dev = XMC4_UART_DEV(uartDev);
    const whal_Xmc4_Uart_Cfg *cfg;
    uintptr_t base;
    whal_Error err;

    if (!dev || !dev->cfg)
        return WHAL_EINVAL;
    cfg = (const whal_Xmc4_Uart_Cfg *)dev->cfg;
    base = dev->base;
    if (cfg->rxSel > WHAL_XMC4_UART_DX0D)
        return WHAL_EINVAL;

    /* Enable the module before any other channel register is written,
     * and select ASC mode only once the channel is configured. */
    whal_Reg32_Write(base, USIC_KSCFG_REG,
                     USIC_KSCFG_MODEN_Msk | USIC_KSCFG_BPMODEN_Msk);
    err = whal_Reg32_ReadPoll(base, USIC_KSCFG_REG, USIC_KSCFG_MODEN_Msk,
                              USIC_KSCFG_MODEN_Msk, cfg->timeout);
    if (err)
        return err;
    whal_Reg32_Update(base, USIC_CCR_REG, USIC_CCR_MODE_Msk, 0);

    err = whal_Xmc4_Uart_SetBaud(base, cfg->clockHz, cfg->baud);
    if (err)
        return err;

    /* One stop bit, sample at mid-bit with majority decision. PSR.BUSY
     * reports the transmitter only. */
    whal_Reg32_Write(base, USIC_PCR_REG,
                     (((UART_OVERSAMPLING >> 1) + 1) << USIC_PCR_SP_Pos) |
                     USIC_PCR_SMD_Msk | USIC_PCR_TSTEN_Msk);
    whal_Reg32_Write(base, USIC_SCTR_REG,
                     ((UART_DATA_BITS - 1) << USIC_SCTR_WLE_Pos) |
                     ((UART_DATA_BITS - 1) << USIC_SCTR_FLE_Pos) |
                     (1UL << USIC_SCTR_TRM_Pos) | USIC_SCTR_PDL_Msk);
    whal_Reg32_Write(base, USIC_TCSR_REG,
                     (1UL << USIC_TCSR_TDEN_Pos) | USIC_TCSR_TDSSM_Msk);
    whal_Reg32_Write(base, USIC_PSCR_REG, 0xFFFFFFFFUL);
    whal_Reg32_Write(base, USIC_CCR_REG, 0);
    whal_Reg32_Update(base, USIC_DX0CR_REG, USIC_DX0CR_DSEL_Msk, cfg->rxSel);

    whal_Reg32_Update(base, USIC_CCR_REG, USIC_CCR_MODE_Msk,
                      USIC_CCR_MODE_ASC);
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Uart_Deinit(whal_Uart *uartDev)
{
    const whal_Uart *dev = XMC4_UART_DEV(uartDev);

    if (!dev)
        return WHAL_EINVAL;
    whal_Reg32_Update(dev->base, USIC_CCR_REG, USIC_CCR_MODE_Msk, 0);
    whal_Reg32_Write(dev->base, USIC_KSCFG_REG, USIC_KSCFG_BPMODEN_Msk);
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Uart_Send(whal_Uart *uartDev, const void *data,
                               size_t dataSz)
{
    const whal_Uart *dev = XMC4_UART_DEV(uartDev);
    const uint8_t *buf = data;
    const whal_Xmc4_Uart_Cfg *cfg;
    whal_Error err;

    if (!dev || !dev->cfg || !data)
        return WHAL_EINVAL;
    cfg = (const whal_Xmc4_Uart_Cfg *)dev->cfg;

    for (size_t i = 0; i < dataSz; i++) {
        err = whal_Reg32_ReadPoll(dev->base, USIC_TCSR_REG, USIC_TCSR_TDV_Msk,
                                  0, cfg->timeout);
        if (err)
            return err;
        whal_Reg32_Write(dev->base, USIC_PSCR_REG, USIC_PSR_TBIF_Msk);
        whal_Reg32_Write(dev->base, USIC_TBUF_REG, buf[i]);
    }
    err = whal_Reg32_ReadPoll(dev->base, USIC_TCSR_REG, USIC_TCSR_TDV_Msk, 0,
                              cfg->timeout);
    if (err)
        return err;
    /* TDV clears when the last byte reaches the shift register; wait until
     * it is on the wire, so the caller may stop the channel or sleep. */
    return whal_Reg32_ReadPoll(dev->base, USIC_PSR_REG, USIC_PSR_BUSY_Msk, 0,
                               cfg->timeout);
}

whal_Error whal_Xmc4_Uart_Recv(whal_Uart *uartDev, void *data, size_t dataSz)
{
    const whal_Uart *dev = XMC4_UART_DEV(uartDev);
    const uint32_t rxMsk = USIC_PSR_RIF_Msk | USIC_PSR_AIF_Msk;
    const uint32_t rdvMsk = USIC_RBUFSR_RDV0_Msk | USIC_RBUFSR_RDV1_Msk;
    const uint32_t errMsk = USIC_PSR_FER0_Msk | USIC_PSR_FER1_Msk |
                            USIC_PSR_DLIF_Msk;
    const whal_Xmc4_Uart_Cfg *cfg;
    uint8_t *buf = data;
    uint32_t psr;

    if (!dev || !dev->cfg || !data)
        return WHAL_EINVAL;
    cfg = (const whal_Xmc4_Uart_Cfg *)dev->cfg;
#ifdef WHAL_CFG_NO_TIMEOUT
    (void)cfg;
#endif

    for (size_t i = 0; i < dataSz; i++) {
        WHAL_TIMEOUT_START(cfg->timeout);
        /* RIF/AIF are events, so two buffered bytes raise one; wait on the
         * per-stage data-valid bits instead. */
        while ((whal_Reg32_Read(dev->base, USIC_RBUFSR_REG) & rdvMsk) == 0) {
            if (WHAL_TIMEOUT_EXPIRED(cfg->timeout))
                return WHAL_ETIMEOUT;
        }
        psr = whal_Reg32_Read(dev->base, USIC_PSR_REG);
        whal_Reg32_Write(dev->base, USIC_PSCR_REG, rxMsk | errMsk);
        buf[i] = (uint8_t)whal_Reg32_Read(dev->base, USIC_RBUF_REG);
        if (psr & errMsk)
            return WHAL_EHARDWARE;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Uart_SendAsync(whal_Uart *uartDev, const void *data,
                                    size_t dataSz)
{
    (void)uartDev;
    (void)data;
    (void)dataSz;
    return WHAL_ENOTSUP;
}

whal_Error whal_Xmc4_Uart_RecvAsync(whal_Uart *uartDev, void *data,
                                    size_t dataSz)
{
    (void)uartDev;
    (void)data;
    (void)dataSz;
    return WHAL_ENOTSUP;
}

#ifndef WHAL_CFG_XMC4_UART_DIRECT_API_MAPPING
const whal_UartDriver whal_Xmc4_Uart_Driver = {
    .Init = whal_Xmc4_Uart_Init,
    .Deinit = whal_Xmc4_Uart_Deinit,
    .Send = whal_Xmc4_Uart_Send,
    .Recv = whal_Xmc4_Uart_Recv,
    .SendAsync = whal_Xmc4_Uart_SendAsync,
    .RecvAsync = whal_Xmc4_Uart_RecvAsync,
};
#endif /* !WHAL_CFG_XMC4_UART_DIRECT_API_MAPPING */
