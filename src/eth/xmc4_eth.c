/* xmc4_eth.c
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
#include "wolfHAL_board.h"  /* provides WHAL_CFG_XMC4_ETH_DEV initializer */
#include <wolfHAL/eth/xmc4_eth.h>
#include <wolfHAL/eth/eth.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>

const whal_Eth whal_Xmc4_Eth_Dev = WHAL_CFG_XMC4_ETH_DEV;

static struct {
    size_t txHead;
    size_t rxHead;
} eth_state;

/* MAC registers (XMC4700 RM 15.8) */
#define ETH_MAC_CONFIGURATION_REG 0x0000
#define ETH_MAC_CONFIGURATION_RE_Msk  (1UL << 2)
#define ETH_MAC_CONFIGURATION_TE_Msk  (1UL << 3)
#define ETH_MAC_CONFIGURATION_DM_Msk  (1UL << 11)
#define ETH_MAC_CONFIGURATION_LM_Msk  (1UL << 12)
#define ETH_MAC_CONFIGURATION_FES_Msk (1UL << 14)

#define ETH_GMII_ADDRESS_REG     0x0010
#define ETH_GMII_ADDRESS_MB_Msk  (1UL << 0)
#define ETH_GMII_ADDRESS_MW_Msk  (1UL << 1)
#define ETH_GMII_ADDRESS_CR_Pos  2
#define ETH_GMII_ADDRESS_CR_Msk  (0xFUL << ETH_GMII_ADDRESS_CR_Pos)
#define ETH_GMII_ADDRESS_MR_Pos  6
#define ETH_GMII_ADDRESS_MR_Msk  (0x1FUL << ETH_GMII_ADDRESS_MR_Pos)
#define ETH_GMII_ADDRESS_PA_Pos  11
#define ETH_GMII_ADDRESS_PA_Msk  (0x1FUL << ETH_GMII_ADDRESS_PA_Pos)
#define ETH_GMII_DATA_REG        0x0014
#define ETH_GMII_DATA_Msk        0xFFFFUL

#define ETH_FLOW_CONTROL_REG     0x0018
#define ETH_FLOW_CONTROL_DZPQ_Msk (1UL << 7)

#define ETH_MAC_ADDRESS0_HIGH_REG 0x0040
#define ETH_MAC_ADDRESS0_LOW_REG  0x0044

/* DMA registers */
#define ETH_BUS_MODE_REG         0x1000
#define ETH_BUS_MODE_SWR_Msk     (1UL << 0)
#define ETH_BUS_MODE_PBL_Pos     8
#define ETH_BUS_MODE_PBL_Msk     (0x3FUL << ETH_BUS_MODE_PBL_Pos)
#define ETH_BUS_MODE_FB_Msk      (1UL << 16)
#define ETH_BUS_MODE_AAL_Msk     (1UL << 25)

#define ETH_TRANSMIT_POLL_DEMAND_REG     0x1004
#define ETH_RECEIVE_POLL_DEMAND_REG      0x1008
#define ETH_RECEIVE_DESC_LIST_ADDR_REG   0x100C
#define ETH_TRANSMIT_DESC_LIST_ADDR_REG  0x1010
#define ETH_STATUS_REG                   0x1014

#define ETH_OPERATION_MODE_REG     0x1018
#define ETH_OPERATION_MODE_SR_Msk  (1UL << 1)
#define ETH_OPERATION_MODE_OSF_Msk (1UL << 2)
#define ETH_OPERATION_MODE_ST_Msk  (1UL << 13)
#define ETH_OPERATION_MODE_TSF_Msk (1UL << 21)
#define ETH_OPERATION_MODE_RSF_Msk (1UL << 25)

/* TX descriptor: control in TDES0, buffer 1 size in TDES1 */
#define TDES0_OWN   (1UL << 31)
#define TDES0_LS    (1UL << 29)
#define TDES0_FS    (1UL << 28)
#define TDES0_TER   (1UL << 21)
#define TDES1_TBS1_Msk 0x1FFFUL

/* RX descriptor: status in RDES0, control and buffer 1 size in RDES1 */
#define RDES0_OWN   (1UL << 31)
#define RDES0_FL_Pos 16
#define RDES0_FL_Msk (0x3FFFUL << RDES0_FL_Pos)
#define RDES0_ES    (1UL << 15)
#define RDES0_FS    (1UL << 9)
#define RDES0_LS    (1UL << 8)
#define RDES1_RER   (1UL << 15)
#define RDES1_RBS1_Msk 0x1FFFUL

#define ETH_RX_BUF_ALIGN_Msk 0x3UL
#define ETH_RX_BUF_MAX       0x1FFCUL
#define ETH_TX_BUF_MAX       0x1FFFUL

#define ETH_PBL 32

#ifdef WHAL_CFG_XMC4_ETH_DIRECT_API_MAPPING
#define whal_Xmc4_Eth_Init      whal_Eth_Init
#define whal_Xmc4_Eth_Deinit    whal_Eth_Deinit
#define whal_Xmc4_Eth_Start     whal_Eth_Start
#define whal_Xmc4_Eth_Stop      whal_Eth_Stop
#define whal_Xmc4_Eth_Send      whal_Eth_Send
#define whal_Xmc4_Eth_Recv      whal_Eth_Recv
#define whal_Xmc4_Eth_MdioRead  whal_Eth_MdioRead
#define whal_Xmc4_Eth_MdioWrite whal_Eth_MdioWrite
#endif /* WHAL_CFG_XMC4_ETH_DIRECT_API_MAPPING */

static void whal_Xmc4_Eth_ArmRx(const whal_Xmc4_Eth_Cfg *cfg, size_t idx)
{
    whal_Xmc4_Eth_Desc *desc = &cfg->rxDescs[idx];

    desc->des[1] = (cfg->rxBufSize & RDES1_RBS1_Msk) |
                   ((idx == cfg->rxDescCount - 1) ? RDES1_RER : 0);
    desc->des[2] = (uintptr_t)(cfg->rxBufs + idx * cfg->rxBufSize);
    desc->des[3] = 0;
    desc->des[0] = RDES0_OWN;
}

static whal_Error whal_Xmc4_Eth_MdioXfer(const whal_Xmc4_Eth_Cfg *cfg,
                                         uint8_t phyAddr, uint8_t reg,
                                         uint32_t mw)
{
    uintptr_t base = whal_Xmc4_Eth_Dev.base;
    whal_Error err;

    err = whal_Reg32_ReadPoll(base, ETH_GMII_ADDRESS_REG,
                              ETH_GMII_ADDRESS_MB_Msk, 0, cfg->timeout);
    if (err)
        return err;
    whal_Reg32_Write(base, ETH_GMII_ADDRESS_REG,
                     whal_SetBits(ETH_GMII_ADDRESS_PA_Msk,
                                  ETH_GMII_ADDRESS_PA_Pos, phyAddr) |
                     whal_SetBits(ETH_GMII_ADDRESS_MR_Msk,
                                  ETH_GMII_ADDRESS_MR_Pos, reg) |
                     whal_SetBits(ETH_GMII_ADDRESS_CR_Msk,
                                  ETH_GMII_ADDRESS_CR_Pos, cfg->mdioCr) |
                     mw | ETH_GMII_ADDRESS_MB_Msk);
    return whal_Reg32_ReadPoll(base, ETH_GMII_ADDRESS_REG,
                               ETH_GMII_ADDRESS_MB_Msk, 0, cfg->timeout);
}

whal_Error whal_Xmc4_Eth_Init(whal_Eth *ethDev)
{
    const whal_Xmc4_Eth_Cfg *cfg =
        (const whal_Xmc4_Eth_Cfg *)whal_Xmc4_Eth_Dev.cfg;
    uintptr_t base = whal_Xmc4_Eth_Dev.base;
    const uint8_t *mac = whal_Xmc4_Eth_Dev.macAddr;
    whal_Error err;
    size_t i;

    (void)ethDev;

    if (!cfg->txDescs || !cfg->txBufs || cfg->txDescCount == 0 ||
        !cfg->rxDescs || !cfg->rxBufs || cfg->rxDescCount == 0 ||
        cfg->txBufSize == 0 || cfg->txBufSize > ETH_TX_BUF_MAX ||
        cfg->rxBufSize == 0 || cfg->rxBufSize > ETH_RX_BUF_MAX ||
        (cfg->rxBufSize & ETH_RX_BUF_ALIGN_Msk) || cfg->conBase == 0)
        return WHAL_EINVAL;

    /* Pin routing and RMII mode first: the DMA reset needs the RX clock. */
    whal_Reg32_Write(cfg->conBase, 0, cfg->con);

    whal_Reg32_Update(base, ETH_BUS_MODE_REG, ETH_BUS_MODE_SWR_Msk,
                      ETH_BUS_MODE_SWR_Msk);
    err = whal_Reg32_ReadPoll(base, ETH_BUS_MODE_REG, ETH_BUS_MODE_SWR_Msk, 0,
                              cfg->timeout);
    if (err)
        return err;

    whal_Reg32_Write(base, ETH_MAC_CONFIGURATION_REG, 0);
    whal_Reg32_Write(base, ETH_FLOW_CONTROL_REG, ETH_FLOW_CONTROL_DZPQ_Msk);
    whal_Reg32_Write(base, ETH_OPERATION_MODE_REG,
                     ETH_OPERATION_MODE_RSF_Msk | ETH_OPERATION_MODE_TSF_Msk |
                     ETH_OPERATION_MODE_OSF_Msk);
    /* 4-word descriptors (ATDS=0), back to back (DSL=0) */
    whal_Reg32_Write(base, ETH_BUS_MODE_REG,
                     ETH_BUS_MODE_AAL_Msk | ETH_BUS_MODE_FB_Msk |
                     whal_SetBits(ETH_BUS_MODE_PBL_Msk, ETH_BUS_MODE_PBL_Pos,
                                  ETH_PBL));

    for (i = 0; i < cfg->txDescCount; i++) {
        cfg->txDescs[i].des[0] = (i == cfg->txDescCount - 1) ? TDES0_TER : 0;
        cfg->txDescs[i].des[1] = 0;
        cfg->txDescs[i].des[2] = (uintptr_t)(cfg->txBufs + i * cfg->txBufSize);
        cfg->txDescs[i].des[3] = 0;
    }
    for (i = 0; i < cfg->rxDescCount; i++)
        whal_Xmc4_Eth_ArmRx(cfg, i);

    whal_Reg32_Write(base, ETH_TRANSMIT_DESC_LIST_ADDR_REG,
                     (uintptr_t)cfg->txDescs);
    whal_Reg32_Write(base, ETH_RECEIVE_DESC_LIST_ADDR_REG,
                     (uintptr_t)cfg->rxDescs);

    /* High first: the Low write moves both halves into the MAC clock
     * domain. */
    whal_Reg32_Write(base, ETH_MAC_ADDRESS0_HIGH_REG,
                     ((uint32_t)mac[5] << 8) | (uint32_t)mac[4]);
    whal_Reg32_Write(base, ETH_MAC_ADDRESS0_LOW_REG,
                     ((uint32_t)mac[3] << 24) | ((uint32_t)mac[2] << 16) |
                     ((uint32_t)mac[1] << 8) | (uint32_t)mac[0]);

    whal_Reg32_Write(base, ETH_STATUS_REG, 0xFFFFFFFFUL);

    eth_state.txHead = 0;
    eth_state.rxHead = 0;

    __asm__ volatile ("dsb sy" ::: "memory");

    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Eth_Stop(whal_Eth *ethDev)
{
    uintptr_t base = whal_Xmc4_Eth_Dev.base;

    (void)ethDev;

    whal_Reg32_Update(base, ETH_OPERATION_MODE_REG,
                      ETH_OPERATION_MODE_ST_Msk, 0);
    whal_Reg32_Update(base, ETH_MAC_CONFIGURATION_REG,
                      ETH_MAC_CONFIGURATION_TE_Msk |
                      ETH_MAC_CONFIGURATION_RE_Msk, 0);
    whal_Reg32_Update(base, ETH_OPERATION_MODE_REG,
                      ETH_OPERATION_MODE_SR_Msk, 0);

    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Eth_Deinit(whal_Eth *ethDev)
{
    whal_Error err;

    err = whal_Xmc4_Eth_Stop(ethDev);
    if (err)
        return err;
    whal_Reg32_Update(whal_Xmc4_Eth_Dev.base, ETH_BUS_MODE_REG,
                      ETH_BUS_MODE_SWR_Msk, ETH_BUS_MODE_SWR_Msk);

    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Eth_Start(whal_Eth *ethDev, uint8_t speed,
                               uint8_t duplex)
{
    uintptr_t base = whal_Xmc4_Eth_Dev.base;

    (void)ethDev;

    if ((speed != WHAL_ETH_SPEED_10 && speed != WHAL_ETH_SPEED_100) ||
        (duplex != WHAL_ETH_DUPLEX_HALF && duplex != WHAL_ETH_DUPLEX_FULL))
        return WHAL_EINVAL;

    whal_Reg32_Update(base, ETH_MAC_CONFIGURATION_REG,
                      ETH_MAC_CONFIGURATION_FES_Msk |
                      ETH_MAC_CONFIGURATION_DM_Msk,
                      ((speed == WHAL_ETH_SPEED_100) ?
                       ETH_MAC_CONFIGURATION_FES_Msk : 0) |
                      ((duplex == WHAL_ETH_DUPLEX_FULL) ?
                       ETH_MAC_CONFIGURATION_DM_Msk : 0));
    whal_Reg32_Update(base, ETH_MAC_CONFIGURATION_REG,
                      ETH_MAC_CONFIGURATION_TE_Msk |
                      ETH_MAC_CONFIGURATION_RE_Msk,
                      ETH_MAC_CONFIGURATION_TE_Msk |
                      ETH_MAC_CONFIGURATION_RE_Msk);
    whal_Reg32_Update(base, ETH_OPERATION_MODE_REG,
                      ETH_OPERATION_MODE_ST_Msk | ETH_OPERATION_MODE_SR_Msk,
                      ETH_OPERATION_MODE_ST_Msk | ETH_OPERATION_MODE_SR_Msk);
    whal_Reg32_Write(base, ETH_RECEIVE_POLL_DEMAND_REG, 0);

    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Eth_Send(whal_Eth *ethDev, const void *frame,
                              size_t len)
{
    const uint8_t *src = (const uint8_t *)frame;
    const whal_Xmc4_Eth_Cfg *cfg =
        (const whal_Xmc4_Eth_Cfg *)whal_Xmc4_Eth_Dev.cfg;
    whal_Xmc4_Eth_Desc *desc;
    uint8_t *txBuf;
    size_t idx;
    size_t i;

    (void)ethDev;

    if (!frame || len == 0 || len > cfg->txBufSize)
        return WHAL_EINVAL;

    idx = eth_state.txHead;
    desc = &cfg->txDescs[idx];
    if (desc->des[0] & TDES0_OWN)
        return WHAL_ENOTREADY;

    txBuf = cfg->txBufs + idx * cfg->txBufSize;
    for (i = 0; i < len; i++)
        txBuf[i] = src[i];

    desc->des[1] = len & TDES1_TBS1_Msk;
    desc->des[2] = (uintptr_t)txBuf;
    __asm__ volatile ("dsb sy" ::: "memory");
    desc->des[0] = TDES0_OWN | TDES0_FS | TDES0_LS |
                   ((idx == cfg->txDescCount - 1) ? TDES0_TER : 0);

    eth_state.txHead = (idx + 1) % cfg->txDescCount;

    __asm__ volatile ("dsb sy" ::: "memory");
    whal_Reg32_Write(whal_Xmc4_Eth_Dev.base, ETH_TRANSMIT_POLL_DEMAND_REG, 0);

    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Eth_Recv(whal_Eth *ethDev, void *frame, size_t *len)
{
    uint8_t *dst = (uint8_t *)frame;
    const whal_Xmc4_Eth_Cfg *cfg =
        (const whal_Xmc4_Eth_Cfg *)whal_Xmc4_Eth_Dev.cfg;
    const uint8_t *rxBuf;
    size_t idx;
    uint32_t rdes0;
    size_t pktLen;
    size_t i;
    whal_Error err = WHAL_SUCCESS;

    (void)ethDev;

    if (!frame || !len)
        return WHAL_EINVAL;

    idx = eth_state.rxHead;
    rdes0 = cfg->rxDescs[idx].des[0];
    if (rdes0 & RDES0_OWN)
        return WHAL_ENOTREADY;

    pktLen = (rdes0 & RDES0_FL_Msk) >> RDES0_FL_Pos;
    if ((rdes0 & RDES0_ES) ||
        (rdes0 & (RDES0_FS | RDES0_LS)) != (RDES0_FS | RDES0_LS) ||
        pktLen > cfg->rxBufSize) {
        err = WHAL_EHARDWARE;
    }
    else {
        if (pktLen > *len) {
            *len = pktLen;
            return WHAL_EINVAL;
        }
        rxBuf = cfg->rxBufs + idx * cfg->rxBufSize;
        for (i = 0; i < pktLen; i++)
            dst[i] = rxBuf[i];
        *len = pktLen;
    }

    whal_Xmc4_Eth_ArmRx(cfg, idx);
    eth_state.rxHead = (idx + 1) % cfg->rxDescCount;

    /* Resume the DMA if it suspended for lack of a free descriptor */
    __asm__ volatile ("dsb sy" ::: "memory");
    whal_Reg32_Write(whal_Xmc4_Eth_Dev.base, ETH_RECEIVE_POLL_DEMAND_REG, 0);

    return err;
}

whal_Error whal_Xmc4_Eth_MdioRead(whal_Eth *ethDev, uint8_t phyAddr,
                                  uint8_t reg, uint16_t *val)
{
    const whal_Xmc4_Eth_Cfg *cfg =
        (const whal_Xmc4_Eth_Cfg *)whal_Xmc4_Eth_Dev.cfg;
    whal_Error err;

    (void)ethDev;

    if (!val || phyAddr > 31 || reg > 31)
        return WHAL_EINVAL;

    err = whal_Xmc4_Eth_MdioXfer(cfg, phyAddr, reg, 0);
    if (err)
        return err;
    *val = (uint16_t)(whal_Reg32_Read(whal_Xmc4_Eth_Dev.base,
                                      ETH_GMII_DATA_REG) & ETH_GMII_DATA_Msk);

    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Eth_MdioWrite(whal_Eth *ethDev, uint8_t phyAddr,
                                   uint8_t reg, uint16_t val)
{
    const whal_Xmc4_Eth_Cfg *cfg =
        (const whal_Xmc4_Eth_Cfg *)whal_Xmc4_Eth_Dev.cfg;
    uintptr_t base = whal_Xmc4_Eth_Dev.base;
    whal_Error err;

    (void)ethDev;

    if (phyAddr > 31 || reg > 31)
        return WHAL_EINVAL;

    err = whal_Reg32_ReadPoll(base, ETH_GMII_ADDRESS_REG,
                              ETH_GMII_ADDRESS_MB_Msk, 0, cfg->timeout);
    if (err)
        return err;
    whal_Reg32_Write(base, ETH_GMII_DATA_REG, val);

    return whal_Xmc4_Eth_MdioXfer(cfg, phyAddr, reg, ETH_GMII_ADDRESS_MW_Msk);
}

whal_Error whal_Xmc4_Eth_Ext_EnableLoopback(whal_Eth *ethDev, uint8_t enable)
{
    (void)ethDev;

    whal_Reg32_Update(whal_Xmc4_Eth_Dev.base, ETH_MAC_CONFIGURATION_REG,
                      ETH_MAC_CONFIGURATION_LM_Msk,
                      enable ? ETH_MAC_CONFIGURATION_LM_Msk : 0);

    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_XMC4_ETH_DIRECT_API_MAPPING
const whal_EthDriver whal_Xmc4_Eth_Driver = {
    .Init = whal_Xmc4_Eth_Init,
    .Deinit = whal_Xmc4_Eth_Deinit,
    .Start = whal_Xmc4_Eth_Start,
    .Stop = whal_Xmc4_Eth_Stop,
    .Send = whal_Xmc4_Eth_Send,
    .Recv = whal_Xmc4_Eth_Recv,
    .MdioRead = whal_Xmc4_Eth_MdioRead,
    .MdioWrite = whal_Xmc4_Eth_MdioWrite,
};
#endif /* !WHAL_CFG_XMC4_ETH_DIRECT_API_MAPPING */
