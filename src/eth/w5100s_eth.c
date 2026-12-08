/* w5100s_eth.c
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
#include "wolfHAL_board.h"  /* provides WHAL_CFG_W5100S_ETH_DEV initializer */
#include <wolfHAL/eth/w5100s_eth.h>
#include <wolfHAL/eth/eth.h>
#include <wolfHAL/spi/spi.h>
#include <wolfHAL/gpio/gpio.h>
#include <wolfHAL/error.h>
#include <wolfHAL/timeout.h>

/* SPI frame: opcode, 16-bit address, then data (W5100S datasheet 6.1). */
#define OP_READ             0x0F
#define OP_WRITE            0xF0

/* Common registers */
#define REG_MR              0x0000
#define REG_SHAR            0x0009
#define REG_IMR             0x0016
#define REG_RMSR            0x001A
#define REG_TMSR            0x001B
#define REG_PHYSR           0x003C
#define REG_VERR            0x0080
#define MR_RST              0x80
#define MSR_S0_8K           0x03
#define VERSION             0x51

/* Socket 0 registers */
#define REG_S0_MR           0x0400
#define REG_S0_CR           0x0401
#define REG_S0_SR           0x0403
#define REG_S0_TX_FSR       0x0420
#define REG_S0_TX_WR        0x0424
#define REG_S0_RX_RSR       0x0426
#define REG_S0_RX_RD        0x0428
#define SN_MR_MACRAW        0x04
#define SN_MR_MF            0x40
#define SN_CR_OPEN          0x01
#define SN_CR_CLOSE         0x10
#define SN_CR_SEND          0x20
#define SN_CR_RECV          0x40
#define SN_SR_MACRAW        0x42

/* Socket 0 owns the whole 8 KB of each buffer. */
#define TX_BASE             0x4000
#define RX_BASE             0x6000
#define BUF_SZ              0x2000
#define BUF_MASK            (BUF_SZ - 1)

/* MACRAW RX: each frame is preceded by its length (header included). */
#define RX_HDR_LEN          2
#define ETH_MIN             60

#define TX_DONE_READS       200
#define STABLE_READS        4

#ifdef WHAL_CFG_W5100S_ETH_DIRECT_API_MAPPING
#define whal_W5100s_Eth_Init      whal_Eth_Init
#define whal_W5100s_Eth_Deinit    whal_Eth_Deinit
#define whal_W5100s_Eth_Start     whal_Eth_Start
#define whal_W5100s_Eth_Stop      whal_Eth_Stop
#define whal_W5100s_Eth_Send      whal_Eth_Send
#define whal_W5100s_Eth_Recv      whal_Eth_Recv
#define whal_W5100s_Eth_MdioRead  whal_Eth_MdioRead
#define whal_W5100s_Eth_MdioWrite whal_Eth_MdioWrite
#endif /* WHAL_CFG_W5100S_ETH_DIRECT_API_MAPPING */

const whal_Eth whal_W5100s_Eth_Dev = WHAL_CFG_W5100S_ETH_DEV;

#define W5100S_CFG \
    ((const whal_W5100s_Eth_Cfg *)whal_W5100s_Eth_Dev.cfg)

/* The host is the only writer of S0_RX_RD and S0_TX_WR, so both are kept
 * here instead of being read back for every frame. */
static struct {
    whal_W5100s_Eth_Stats stats;
    uint16_t rxRd;
    uint16_t txWr;
    uint16_t rxAvail;
    uint8_t rxDirty;
    uint8_t txPending;
    uint8_t open;
} g_w5100s;

static whal_Error W5100s_Xfer(uint8_t op, uint16_t addr, const uint8_t *tx,
                              uint8_t *rx, size_t len)
{
    const whal_W5100s_Eth_Cfg *cfg = W5100S_CFG;
    uint8_t hdr[3];
    whal_Error err;
    whal_Error err2;

    hdr[0] = op;
    hdr[1] = (uint8_t)(addr >> 8);
    hdr[2] = (uint8_t)addr;
    err = whal_Gpio_Set(cfg->gpioDev, cfg->csPin, 0);
    if (!err)
        err = whal_Spi_SendRecv(cfg->spiDev, hdr, sizeof(hdr), NULL, 0);
    if (!err)
        err = whal_Spi_SendRecv(cfg->spiDev, tx, tx ? len : 0, rx,
                                rx ? len : 0);
    err2 = whal_Gpio_Set(cfg->gpioDev, cfg->csPin, 1);
    return err ? err : err2;
}

static whal_Error W5100s_Read(uint16_t addr, uint8_t *buf, size_t len)
{
    return W5100s_Xfer(OP_READ, addr, NULL, buf, len);
}

static whal_Error W5100s_Write(uint16_t addr, const uint8_t *buf, size_t len)
{
    return W5100s_Xfer(OP_WRITE, addr, buf, NULL, len);
}

static whal_Error W5100s_Write8(uint16_t addr, uint8_t v)
{
    return W5100s_Write(addr, &v, 1);
}

static whal_Error W5100s_Read16(uint16_t addr, uint16_t *v)
{
    uint8_t b[2];
    whal_Error err;

    err = W5100s_Read(addr, b, sizeof(b));
    *v = (uint16_t)(((uint16_t)b[0] << 8) | b[1]);
    return err;
}

static whal_Error W5100s_Write16(uint16_t addr, uint16_t v)
{
    uint8_t b[2];

    b[0] = (uint8_t)(v >> 8);
    b[1] = (uint8_t)v;
    return W5100s_Write(addr, b, sizeof(b));
}

/* RX_RSR and TX_FSR change underneath the host; take the value only once
 * two consecutive reads agree (W5100S datasheet, Sn_RX_RSR). */
static whal_Error W5100s_Read16Stable(uint16_t addr, uint16_t *v)
{
    uint16_t b;
    whal_Error err;

    err = W5100s_Read16(addr, v);
    for (int i = 0; !err && i < STABLE_READS; i++) {
        err = W5100s_Read16(addr, &b);
        if (err || b == *v)
            return err;
        *v = b;
    }
    return err ? err : WHAL_ENOTREADY;
}

/* Write Sn_CR and wait for the chip to clear it. */
static whal_Error W5100s_Command(uint8_t cmd)
{
    whal_Timeout *timeout = W5100S_CFG->timeout;
    whal_Error err;
    uint8_t cr;

#ifdef WHAL_CFG_NO_TIMEOUT
    (void)timeout;
#endif
    err = W5100s_Write8(REG_S0_CR, cmd);
    if (err)
        return err;
    WHAL_TIMEOUT_START(timeout);
    for (;;) {
        err = W5100s_Read(REG_S0_CR, &cr, 1);
        if (err || cr == 0)
            return err;
        if (WHAL_TIMEOUT_EXPIRED(timeout))
            return WHAL_ETIMEOUT;
    }
}

/* Copy to or from a ring buffer, wrapping at its end. */
static whal_Error W5100s_Ring(uint8_t op, uint16_t base, uint16_t ptr,
                              const uint8_t *tx, uint8_t *rx, size_t len)
{
    size_t off = ptr & BUF_MASK;
    size_t first = BUF_SZ - off;
    whal_Error err;

    if (first > len)
        first = len;
    err = W5100s_Xfer(op, (uint16_t)(base + off), tx, rx, first);
    if (!err && first < len) {
        err = W5100s_Xfer(op, base, tx ? tx + first : NULL,
                          rx ? rx + first : NULL, len - first);
    }
    return err;
}

static whal_Error W5100s_Open(void)
{
    uint8_t mr = SN_MR_MACRAW;
    uint8_t sr;
    whal_Error err;

    if (W5100S_CFG->macFilter)
        mr |= SN_MR_MF;
    err = W5100s_Write8(REG_S0_MR, mr);
    if (!err)
        err = W5100s_Command(SN_CR_OPEN);
    if (!err)
        err = W5100s_Read(REG_S0_SR, &sr, 1);
    if (!err && sr != SN_SR_MACRAW)
        err = WHAL_EHARDWARE;
    if (!err)
        err = W5100s_Read16(REG_S0_RX_RD, &g_w5100s.rxRd);
    if (!err)
        err = W5100s_Read16(REG_S0_TX_WR, &g_w5100s.txWr);
    g_w5100s.rxAvail = 0;
    g_w5100s.rxDirty = 0;
    g_w5100s.txPending = 0;
    g_w5100s.open = (err == WHAL_SUCCESS);
    return err;
}

/* Hand the consumed part of the RX ring back to the chip. */
static whal_Error W5100s_RxCommit(void)
{
    whal_Error err = WHAL_SUCCESS;

    if (g_w5100s.rxDirty) {
        err = W5100s_Write16(REG_S0_RX_RD, g_w5100s.rxRd);
        if (!err)
            err = W5100s_Command(SN_CR_RECV);
        if (!err)
            g_w5100s.rxDirty = 0;
    }
    return err;
}

whal_Error whal_W5100s_Eth_Init(whal_Eth *ethDev)
{
    const whal_W5100s_Eth_Cfg *cfg = W5100S_CFG;
    uint8_t chk[6];
    uint8_t v;
    whal_Error err;

    (void)ethDev;

    if (!cfg || !cfg->spiComCfg)
        return WHAL_EINVAL;

    g_w5100s.open = 0;
    g_w5100s.stats = (whal_W5100s_Eth_Stats){0};

    err = whal_Gpio_Set(cfg->gpioDev, cfg->csPin, 1);
    if (err)
        return err;
    err = whal_Spi_StartCom(cfg->spiDev, cfg->spiComCfg);
    if (err)
        return err;

    err = W5100s_Write8(REG_MR, MR_RST);
    if (err)
        goto cleanup;
    WHAL_TIMEOUT_START(cfg->timeout);
    for (;;) {
        err = W5100s_Read(REG_MR, &v, 1);
        if (err || (v & MR_RST) == 0)
            break;
        if (WHAL_TIMEOUT_EXPIRED(cfg->timeout)) {
            err = WHAL_ETIMEOUT;
            break;
        }
    }
    if (err)
        goto cleanup;

    err = W5100s_Read(REG_VERR, &v, 1);
    if (!err && v != VERSION)
        err = WHAL_EHARDWARE;
    if (err)
        goto cleanup;

    err = W5100s_Write(REG_SHAR, whal_W5100s_Eth_Dev.macAddr, sizeof(chk));
    if (!err)
        err = W5100s_Read(REG_SHAR, chk, sizeof(chk));
    for (size_t i = 0; !err && i < sizeof(chk); i++) {
        if (chk[i] != whal_W5100s_Eth_Dev.macAddr[i])
            err = WHAL_EHARDWARE;
    }
    if (!err)
        err = W5100s_Write8(REG_IMR, 0);
    if (!err)
        err = W5100s_Write8(REG_RMSR, MSR_S0_8K);
    if (!err)
        err = W5100s_Write8(REG_TMSR, MSR_S0_8K);
    if (!err)
        err = W5100s_Open();

cleanup:
    whal_Spi_EndCom(cfg->spiDev);
    return err;
}

whal_Error whal_W5100s_Eth_Deinit(whal_Eth *ethDev)
{
    const whal_W5100s_Eth_Cfg *cfg = W5100S_CFG;
    whal_Error err;

    (void)ethDev;

    if (!g_w5100s.open)
        return WHAL_SUCCESS;
    err = whal_Spi_StartCom(cfg->spiDev, cfg->spiComCfg);
    if (err)
        return err;
    err = W5100s_Command(SN_CR_CLOSE);
    whal_Spi_EndCom(cfg->spiDev);
    g_w5100s.open = 0;
    return err;
}

whal_Error whal_W5100s_Eth_Start(whal_Eth *ethDev, uint8_t speed,
                                 uint8_t duplex)
{
    (void)ethDev;
    (void)speed;
    (void)duplex;
    return WHAL_SUCCESS;
}

whal_Error whal_W5100s_Eth_Stop(whal_Eth *ethDev)
{
    (void)ethDev;
    return WHAL_SUCCESS;
}

/* One frame is in flight at a time, so the previous SEND has left the chip
 * once the whole TX buffer is free again. */
static whal_Error W5100s_TxDone(void)
{
    uint16_t fsr;
    whal_Error err;

    for (int i = 0; i < TX_DONE_READS; i++) {
        err = W5100s_Read16(REG_S0_TX_FSR, &fsr);
        if (err)
            return err;
        if (fsr == BUF_SZ) {
            g_w5100s.txPending = 0;
            return WHAL_SUCCESS;
        }
    }
    return WHAL_ENOTREADY;
}

whal_Error whal_W5100s_Eth_Send(whal_Eth *ethDev, const void *frame,
                                size_t len)
{
    static const uint8_t pad[ETH_MIN];
    const whal_W5100s_Eth_Cfg *cfg = W5100S_CFG;
    size_t flen;
    uint16_t txWr;
    whal_Error err;

    (void)ethDev;

    if (!frame || len == 0 || len > WHAL_W5100S_ETH_FRAME_MAX)
        return WHAL_EINVAL;
    if (!g_w5100s.open)
        return WHAL_ENOTREADY;

    err = whal_Spi_StartCom(cfg->spiDev, cfg->spiComCfg);
    if (err)
        return err;
    if (g_w5100s.txPending) {
        err = W5100s_TxDone();
        if (err) {
            if (err == WHAL_ENOTREADY)
                g_w5100s.stats.txBusy++;
            goto cleanup;
        }
    }

    flen = (len < ETH_MIN) ? ETH_MIN : len;
    err = W5100s_Ring(OP_WRITE, TX_BASE, g_w5100s.txWr,
                      (const uint8_t *)frame, NULL, len);
    if (!err && flen > len) {
        err = W5100s_Ring(OP_WRITE, TX_BASE, (uint16_t)(g_w5100s.txWr + len),
                          pad, NULL, flen - len);
    }
    if (err)
        goto cleanup;
    txWr = (uint16_t)(g_w5100s.txWr + flen);
    err = W5100s_Write16(REG_S0_TX_WR, txWr);
    if (err)
        goto cleanup;
    g_w5100s.txWr = txWr;
    g_w5100s.txPending = 1;
    err = W5100s_Command(SN_CR_SEND);
    if (!err) {
        g_w5100s.stats.txFrames++;
    }
    else {
        /* Whether the chip took the SEND is unknown, and S0_TX_WR has moved,
         * so S0_TX_FSR may never read full again: reopen the socket. */
        (void)W5100s_Command(SN_CR_CLOSE);
        (void)W5100s_Open();
    }

cleanup:
    whal_Spi_EndCom(cfg->spiDev);
    return err;
}

whal_Error whal_W5100s_Eth_Recv(whal_Eth *ethDev, void *frame, size_t *len)
{
    const whal_W5100s_Eth_Cfg *cfg = W5100S_CFG;
    uint8_t hdr[RX_HDR_LEN];
    uint16_t avail;
    size_t total;
    size_t flen;
    whal_Error err;

    (void)ethDev;

    if (!frame || !len)
        return WHAL_EINVAL;
    if (!g_w5100s.open)
        return WHAL_ENOTREADY;

    err = whal_Spi_StartCom(cfg->spiDev, cfg->spiComCfg);
    if (err)
        return err;

    /* One read of S0_RX_RSR covers every frame already in the ring. */
    if (g_w5100s.rxAvail <= RX_HDR_LEN) {
        err = W5100s_RxCommit();
        if (!err)
            err = W5100s_Read16(REG_S0_RX_RSR, &avail);
        if (!err && avail != 0)
            err = W5100s_Read16Stable(REG_S0_RX_RSR, &avail);
        if (err)
            goto cleanup;
        g_w5100s.rxAvail = avail;
        if (avail <= RX_HDR_LEN) {
            err = WHAL_ENOTREADY;
            goto cleanup;
        }
    }

    err = W5100s_Ring(OP_READ, RX_BASE, g_w5100s.rxRd, NULL, hdr, sizeof(hdr));
    if (err)
        goto cleanup;
    total = ((size_t)hdr[0] << 8) | hdr[1];
    if (total <= RX_HDR_LEN || total > g_w5100s.rxAvail ||
        total - RX_HDR_LEN > WHAL_W5100S_ETH_FRAME_MAX) {
        /* Lost framing: closing and reopening the socket is the only way
         * to rewind its pointers. */
        g_w5100s.stats.rxResync++;
        (void)W5100s_Command(SN_CR_CLOSE);
        (void)W5100s_Open();
        err = WHAL_EHARDWARE;
        goto cleanup;
    }
    flen = total - RX_HDR_LEN;
    if (flen > *len) {
        *len = flen;
        err = WHAL_EINVAL;
        goto cleanup;
    }
    err = W5100s_Ring(OP_READ, RX_BASE, (uint16_t)(g_w5100s.rxRd + RX_HDR_LEN),
                      NULL, (uint8_t *)frame, flen);
    if (err)
        goto cleanup;
    *len = flen;
    g_w5100s.stats.rxFrames++;
    g_w5100s.rxRd = (uint16_t)(g_w5100s.rxRd + total);
    g_w5100s.rxAvail = (uint16_t)(g_w5100s.rxAvail - total);
    g_w5100s.rxDirty = 1;
    /* The frame is out either way; a failed commit stays dirty and is
     * retried on the next call. */
    if (g_w5100s.rxAvail <= RX_HDR_LEN)
        (void)W5100s_RxCommit();

cleanup:
    whal_Spi_EndCom(cfg->spiDev);
    return err;
}

whal_Error whal_W5100s_Eth_MdioRead(whal_Eth *ethDev, uint8_t phyAddr,
                                    uint8_t reg, uint16_t *val)
{
    (void)ethDev;
    (void)phyAddr;
    (void)reg;
    if (!val)
        return WHAL_EINVAL;
    return WHAL_ENOTSUP;
}

whal_Error whal_W5100s_Eth_MdioWrite(whal_Eth *ethDev, uint8_t phyAddr,
                                     uint8_t reg, uint16_t val)
{
    (void)ethDev;
    (void)phyAddr;
    (void)reg;
    (void)val;
    return WHAL_ENOTSUP;
}

whal_Error whal_W5100s_Eth_Ext_GetPhyStatus(whal_Eth *ethDev, uint8_t *physr)
{
    const whal_W5100s_Eth_Cfg *cfg = W5100S_CFG;
    whal_Error err;

    (void)ethDev;

    if (!physr)
        return WHAL_EINVAL;
    err = whal_Spi_StartCom(cfg->spiDev, cfg->spiComCfg);
    if (err)
        return err;
    err = W5100s_Read(REG_PHYSR, physr, 1);
    whal_Spi_EndCom(cfg->spiDev);
    return err;
}

whal_Error whal_W5100s_Eth_Ext_GetStats(whal_Eth *ethDev,
                                        whal_W5100s_Eth_Stats *stats)
{
    (void)ethDev;
    if (!stats)
        return WHAL_EINVAL;
    *stats = g_w5100s.stats;
    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_W5100S_ETH_DIRECT_API_MAPPING
const whal_EthDriver whal_W5100s_Eth_Driver = {
    .Init = whal_W5100s_Eth_Init,
    .Deinit = whal_W5100s_Eth_Deinit,
    .Start = whal_W5100s_Eth_Start,
    .Stop = whal_W5100s_Eth_Stop,
    .Send = whal_W5100s_Eth_Send,
    .Recv = whal_W5100s_Eth_Recv,
    .MdioRead = whal_W5100s_Eth_MdioRead,
    .MdioWrite = whal_W5100s_Eth_MdioWrite,
};
#endif /* !WHAL_CFG_W5100S_ETH_DIRECT_API_MAPPING */
