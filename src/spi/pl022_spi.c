/* pl022_spi.c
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
#ifdef WHAL_CFG_PL022_SPI_SINGLE_INSTANCE
#include "wolfHAL_board.h"  /* provides WHAL_CFG_PL022_SPI_DEV initializer */
#endif
#include <wolfHAL/spi/pl022_spi.h>
#include <wolfHAL/spi/spi.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>
#include <wolfHAL/timeout.h>

/* Register map: Arm PrimeCell SSP (PL022) TRM, DDI 0194, 3.2. */
#define SSP_CR0_REG         0x00
#define SSP_CR0_DSS_Pos     0
#define SSP_CR0_DSS_Msk     (WHAL_BITMASK(4) << SSP_CR0_DSS_Pos)
#define SSP_CR0_SPO_Pos     6
#define SSP_CR0_SPO_Msk     (1UL << SSP_CR0_SPO_Pos)
#define SSP_CR0_SPH_Pos     7
#define SSP_CR0_SPH_Msk     (1UL << SSP_CR0_SPH_Pos)
#define SSP_CR0_SCR_Pos     8
#define SSP_CR0_SCR_Msk     (WHAL_BITMASK(8) << SSP_CR0_SCR_Pos)

#define SSP_CR1_REG         0x04
#define SSP_CR1_SSE_Msk     (1UL << 1)
#define SSP_CR1_MS_Msk      (1UL << 2)

#define SSP_DR_REG          0x08

#define SSP_SR_REG          0x0C
#define SSP_SR_TNF_Msk      (1UL << 1)
#define SSP_SR_RNE_Msk      (1UL << 2)
#define SSP_SR_BSY_Msk      (1UL << 4)

#define SSP_CPSR_REG        0x10
#define SSP_CPSR_MAX        254UL
#define SSP_SCR_MAX         256UL

#define SSP_FIFO_DEPTH      8
#define SSP_ICR_REG         0x20
#define SSP_ICR_RORIC_Msk   (1UL << 0)

#ifdef WHAL_CFG_PL022_SPI_DIRECT_API_MAPPING
#define whal_Pl022_Spi_Init     whal_Spi_Init
#define whal_Pl022_Spi_Deinit   whal_Spi_Deinit
#define whal_Pl022_Spi_StartCom whal_Spi_StartCom
#define whal_Pl022_Spi_EndCom   whal_Spi_EndCom
#define whal_Pl022_Spi_SendRecv whal_Spi_SendRecv
#endif /* WHAL_CFG_PL022_SPI_DIRECT_API_MAPPING */

#ifdef WHAL_CFG_PL022_SPI_SINGLE_INSTANCE
const whal_Spi whal_Pl022_Spi_Dev = WHAL_CFG_PL022_SPI_DEV;
#define PL022_DEV(spiDev) ((void)(spiDev), &whal_Pl022_Spi_Dev)
#else
#define PL022_DEV(spiDev) ((const whal_Spi *)(spiDev))
#endif

whal_Error whal_Pl022_Spi_Init(whal_Spi *spiDev)
{
    const whal_Spi *dev = PL022_DEV(spiDev);

    if (!dev || !dev->cfg)
        return WHAL_EINVAL;

    whal_Reg32_Write(dev->base, SSP_CR1_REG, 0);
    return WHAL_SUCCESS;
}

whal_Error whal_Pl022_Spi_Deinit(whal_Spi *spiDev)
{
    const whal_Spi *dev = PL022_DEV(spiDev);

    if (!dev || !dev->cfg)
        return WHAL_EINVAL;

    whal_Reg32_Write(dev->base, SSP_CR1_REG, 0);
    return WHAL_SUCCESS;
}

whal_Error whal_Pl022_Spi_StartCom(whal_Spi *spiDev, whal_Spi_ComCfg *comCfg)
{
    const whal_Spi *dev = PL022_DEV(spiDev);
    const whal_Pl022_Spi_Cfg *cfg;
    uint32_t cps;
    uint32_t div = SSP_SCR_MAX;
    uint32_t cr0;
    uint32_t q;

    if (!dev || !dev->cfg || !comCfg)
        return WHAL_EINVAL;
    if (comCfg->wordSz < 4 || comCfg->wordSz > 16 || comCfg->mode > 3 ||
        comCfg->dataLines != 1 || comCfg->freq == 0) {
        return WHAL_EINVAL;
    }
    cfg = (const whal_Pl022_Spi_Cfg *)dev->cfg;

    /* Smallest prescaler whose post-divider reaches freq; the rate is
     * rounded down so it never exceeds what the device allows. */
    /* ceil(ceil(pclk / freq) / cps) == ceil(pclk / (cps * freq)), without
     * a 64-bit divide: this runs at the start of every transaction. */
    q = cfg->pclk / comCfg->freq + ((cfg->pclk % comCfg->freq) != 0);
    for (cps = 2; cps <= SSP_CPSR_MAX; cps += 2) {
        div = (q + cps - 1) / cps;
        if (div == 0)
            div = 1;
        if (div <= SSP_SCR_MAX)
            break;
    }
    /* Below pclk / (254 * 256) no divider is slow enough. */
    if (cps > SSP_CPSR_MAX)
        return WHAL_EINVAL;

    cr0 = whal_SetBits(SSP_CR0_DSS_Msk, SSP_CR0_DSS_Pos,
                       (uint32_t)comCfg->wordSz - 1) |
          whal_SetBits(SSP_CR0_SPO_Msk, SSP_CR0_SPO_Pos,
                       (comCfg->mode >> 1) & 1) |
          whal_SetBits(SSP_CR0_SPH_Msk, SSP_CR0_SPH_Pos, comCfg->mode & 1) |
          whal_SetBits(SSP_CR0_SCR_Msk, SSP_CR0_SCR_Pos, div - 1);

    /* Settings change only while SSE is clear (DDI 0194 3.3.2). */
    whal_Reg32_Write(dev->base, SSP_CR1_REG, 0);
    whal_Reg32_Write(dev->base, SSP_CPSR_REG, cps);
    whal_Reg32_Write(dev->base, SSP_CR0_REG, cr0);
    whal_Reg32_Write(dev->base, SSP_CR1_REG, SSP_CR1_SSE_Msk);
    return WHAL_SUCCESS;
}

whal_Error whal_Pl022_Spi_EndCom(whal_Spi *spiDev)
{
    const whal_Spi *dev = PL022_DEV(spiDev);

    if (!dev || !dev->cfg)
        return WHAL_EINVAL;

    whal_Reg32_Write(dev->base, SSP_CR1_REG, 0);
    return WHAL_SUCCESS;
}

/* Idle FIFO polls between timeout checks: reading the tick on every pass
 * costs more than a byte takes at a fast SPI clock. */
#define PL022_IDLE_POLLS_MASK   63U

/* 8-bit frames: at a fast SPI clock a byte lasts a few dozen CPU cycles, so
 * the common cases get their own loops. */
static whal_Error Pl022_SendRecv8(uintptr_t base, whal_Timeout *timeout,
                                  const uint8_t *tx, size_t txLen,
                                  uint8_t *rx, size_t rxLen)
{
    size_t total = (txLen > rxLen) ? txLen : rxLen;
    size_t sent = 0;
    size_t got = 0;
    uint32_t w;
    uint32_t idle = 0;

    if (rxLen == 0) {
        /* Write only: keep the TX FIFO full and discard what comes back;
         * the receive overrun this causes is cleared at the end. */
        while (sent < txLen) {
            if (whal_Reg32_Read(base, SSP_SR_REG) & SSP_SR_TNF_Msk)
                whal_Reg32_Write(base, SSP_DR_REG, tx[sent++]);
            else if ((++idle & PL022_IDLE_POLLS_MASK) == 0 &&
                     WHAL_TIMEOUT_EXPIRED(timeout))
                return WHAL_ETIMEOUT;
        }
        while (whal_Reg32_Read(base, SSP_SR_REG) & SSP_SR_BSY_Msk) {
            if (WHAL_TIMEOUT_EXPIRED(timeout))
                return WHAL_ETIMEOUT;
        }
        while (whal_Reg32_Read(base, SSP_SR_REG) & SSP_SR_RNE_Msk)
            (void)whal_Reg32_Read(base, SSP_DR_REG);
        whal_Reg32_Write(base, SSP_ICR_REG, SSP_ICR_RORIC_Msk);
        return WHAL_SUCCESS;
    }
    while (got < total) {
        if (sent < total && (sent - got) < SSP_FIFO_DEPTH) {
            whal_Reg32_Write(base, SSP_DR_REG,
                             (sent < txLen) ? tx[sent] : 0xFF);
            sent++;
        }
        if (whal_Reg32_Read(base, SSP_SR_REG) & SSP_SR_RNE_Msk) {
            w = whal_Reg32_Read(base, SSP_DR_REG);
            if (got < rxLen)
                rx[got] = (uint8_t)w;
            got++;
        }
        else if ((++idle & PL022_IDLE_POLLS_MASK) == 0 &&
                 WHAL_TIMEOUT_EXPIRED(timeout)) {
            return WHAL_ETIMEOUT;
        }
    }
    while (whal_Reg32_Read(base, SSP_SR_REG) & SSP_SR_BSY_Msk) {
        if (WHAL_TIMEOUT_EXPIRED(timeout))
            return WHAL_ETIMEOUT;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Pl022_Spi_SendRecv(whal_Spi *spiDev, const void *tx,
                                   size_t txLen, void *rx, size_t rxLen)
{
    const whal_Spi *dev = PL022_DEV(spiDev);
    const whal_Pl022_Spi_Cfg *cfg;
    const uint8_t *txBuf = (const uint8_t *)tx;
    uint8_t *rxBuf = (uint8_t *)rx;
    uintptr_t base;
    size_t total;
    size_t sent = 0;
    size_t got = 0;
    size_t step;
    uint32_t sr;
    uint32_t w;
    int progress;

    if (!dev || !dev->cfg || (!tx && txLen) || (!rx && rxLen))
        return WHAL_EINVAL;
    cfg = (const whal_Pl022_Spi_Cfg *)dev->cfg;
    base = dev->base;

    step = (whal_GetBits(SSP_CR0_DSS_Msk, SSP_CR0_DSS_Pos,
                         whal_Reg32_Read(base, SSP_CR0_REG)) >= 8) ? 2 : 1;
    if (step == 2 && ((txLen & 1) || (rxLen & 1)))
        return WHAL_EINVAL;
    total = (txLen > rxLen) ? txLen : rxLen;

    WHAL_TIMEOUT_START(cfg->timeout);
    if (step == 1)
        return Pl022_SendRecv8(base, cfg->timeout, txBuf, txLen, rxBuf, rxLen);
    while (got < total) {
        progress = 0;
        sr = whal_Reg32_Read(base, SSP_SR_REG);
        /* Fewer than a FIFO of words in flight: the TX FIFO has room and
         * the RX FIFO cannot overrun. */
        if (sent < total && (sent - got) < SSP_FIFO_DEPTH * step &&
            (sr & SSP_SR_TNF_Msk)) {
            w = (sent < txLen) ? txBuf[sent] : 0xFF;
            if (step == 2)
                w |= (uint32_t)((sent + 1 < txLen) ? txBuf[sent + 1] : 0xFF)
                     << 8;
            whal_Reg32_Write(base, SSP_DR_REG, w);
            sent += step;
            progress = 1;
        }
        if (sr & SSP_SR_RNE_Msk) {
            w = whal_Reg32_Read(base, SSP_DR_REG);
            if (got < rxLen)
                rxBuf[got] = (uint8_t)w;
            if (step == 2 && got + 1 < rxLen)
                rxBuf[got + 1] = (uint8_t)(w >> 8);
            got += step;
            progress = 1;
        }
        if (!progress && WHAL_TIMEOUT_EXPIRED(cfg->timeout))
            return WHAL_ETIMEOUT;
    }
    return whal_Reg32_ReadPoll(base, SSP_SR_REG, SSP_SR_BSY_Msk, 0,
                               cfg->timeout);
}

#ifndef WHAL_CFG_PL022_SPI_DIRECT_API_MAPPING
const whal_SpiDriver whal_Pl022_Spi_Driver = {
    .Init = whal_Pl022_Spi_Init,
    .Deinit = whal_Pl022_Spi_Deinit,
    .StartCom = whal_Pl022_Spi_StartCom,
    .EndCom = whal_Pl022_Spi_EndCom,
    .SendRecv = whal_Pl022_Spi_SendRecv,
};
#endif /* !WHAL_CFG_PL022_SPI_DIRECT_API_MAPPING */
