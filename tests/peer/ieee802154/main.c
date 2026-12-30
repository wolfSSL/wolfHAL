/* main.c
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

/*
 * Peer for the IEEE 802.15.4 peer tests.
 *
 * Runs on a second board and follows commands sent over the air by
 * tests/ieee802154/test_ieee802154_peer.c. ieee802154_peer.h describes the
 * commands. The LED is on while the peer is ready.
 */

#include <stdint.h>
#include <stdbool.h>
#include <wolfHAL/wolfHAL.h>
#include "wolfHAL_board.h"
#include "ieee802154_peer.h"

#define PEER_BUSY_MS        100
#define PEER_TX_MS          500

#ifndef BOARD_LED_ON
#define BOARD_LED_ON        1
#endif

typedef struct {
    uint8_t delayMs;
    uint8_t count;
    uint8_t gapMs;
    uint8_t retries;
    size_t len;
    uint8_t frame[WHAL_IEEE802154_FRAME_MAX];
} Burst;

static volatile bool g_cmdReady;
static uint8_t g_cmd[WHAL_IEEE802154_FRAME_MAX];
static volatile size_t g_cmdLen;

static uint8_t g_reply[PEER_BODY_POS + PEER_REPORT_REPLY_SZ];
static size_t g_replyLen;

static volatile bool g_txDone;
static volatile whal_Ieee802154_TxStatus g_txStatus;
static volatile bool g_txAcked;
static volatile bool g_txPending;

static volatile uint8_t g_heard;
static volatile uint8_t g_lastLen;
static volatile uint16_t g_lastSum;

static Burst g_burst;
static uint32_t g_acked;
static uint32_t g_pending;
static uint32_t g_failed;

static void Peer_RxIndication(void *ctx, const whal_Ieee802154_RxInfo *rx)
{
    (void)ctx;

    if (Peer_IsCommand(rx->frame, rx->len)) {
        if (g_cmdReady || (rx->frame[PEER_CMD_POS] & PEER_REPLY)) {
            return;
        }
        for (size_t i = 0; i < rx->len; i++) {
            g_cmd[i] = rx->frame[i];
        }
        g_cmdLen = rx->len;
        g_cmdReady = true;
        return;
    }

    if (Peer_IsOnPan(rx->frame, rx->len)) {
        g_lastLen = (uint8_t)rx->len;
        g_lastSum = Peer_Checksum(rx->frame, rx->len);
        g_heard++;
    }
}

static void Peer_TxConfirm(void *ctx, const whal_Ieee802154_TxInfo *tx)
{
    (void)ctx;

    g_txStatus = tx->status;
    g_txAcked = tx->status == WHAL_IEEE802154_TX_SUCCESS && tx->ack &&
                tx->ackLen > 0;
    g_txPending = g_txAcked && (tx->ack[0] & PEER_FCF_PENDING);
    g_txDone = true;
}

static const whal_Ieee802154_Callbacks g_peerCb = {
    .RxIndication = Peer_RxIndication,
    .TxConfirm = Peer_TxConfirm,
};

static whal_Error Peer_Configure(bool promiscuous)
{
    whal_Ieee802154_AttrVal val = { .u8 = promiscuous };
    whal_Error err;

    err = whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                  WHAL_IEEE802154_ATTR_PROMISCUOUS, &val);
    if (err) {
        return err;
    }

    g_heard = 0;
    g_lastLen = 0;
    g_lastSum = 0;

    return WHAL_SUCCESS;
}

static whal_Error Peer_Setup(void)
{
    static const whal_Ieee802154_AttrVal extAddr = { .bytes = PEER_EXT_ADDR };
    whal_Ieee802154_AttrVal val;
    whal_Error err;

    val.u8 = PEER_CHANNEL;
    err = whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                  WHAL_IEEE802154_ATTR_CHANNEL, &val);
    if (err) {
        return err;
    }

    val.i8 = PEER_TX_POWER_DBM;
    err = whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                  WHAL_IEEE802154_ATTR_TX_POWER, &val);
    if (err) {
        return err;
    }

    val.u16 = PEER_PAN_ID;
    err = whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                  WHAL_IEEE802154_ATTR_PAN_ID, &val);
    if (err) {
        return err;
    }

    val.u16 = PEER_ADDR;
    err = whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                  WHAL_IEEE802154_ATTR_SHORT_ADDR, &val);
    if (err) {
        return err;
    }

    err = whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                  WHAL_IEEE802154_ATTR_EXT_ADDR, &extAddr);
    if (err) {
        return err;
    }

    Board_Ieee802154SetCallbacks(&g_peerCb, NULL);

    val.u8 = 1;
    return whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                   WHAL_IEEE802154_ATTR_RX_ON_WHEN_IDLE, &val);
}

/* Returns false if the frame was never transmitted. */
static bool Peer_Transmit(const uint8_t *frame, size_t len, uint8_t retries)
{
    const whal_Ieee802154_TxCfg txCfg = {
        .csmaCa = true,
        .maxCsmaBackoffs = 5,
        .minBe = 3,
        .maxBe = 5,
        .maxFrameRetries = retries,
    };
    whal_Error err = WHAL_ENOTREADY;

    g_txDone = false;
    for (int i = 0; i < PEER_BUSY_MS && err == WHAL_ENOTREADY; i++) {
        err = whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame, len,
                                       &txCfg);
        if (err == WHAL_ENOTREADY) {
            Board_WaitMs(1);
        }
    }
    if (err) {
        return false;
    }

    for (int i = 0; i < PEER_TX_MS && !g_txDone; i++) {
        Board_WaitMs(1);
    }
    return g_txDone &&
           g_txStatus != WHAL_IEEE802154_TX_CHANNEL_ACCESS_FAILURE;
}

static whal_Error Peer_LoadBurst(const uint8_t *body, size_t bodyLen)
{
    size_t frameLen;

    if (bodyLen <= PEER_SEND_SZ + PEER_SEQ_POS) {
        return WHAL_EINVAL;
    }

    frameLen = bodyLen - PEER_SEND_SZ;
    if (body[1] == 0 || body[1] > PEER_BURST_MAX || body[4] < frameLen ||
        body[4] > WHAL_IEEE802154_FRAME_MAX) {
        return WHAL_EINVAL;
    }

    g_burst.delayMs = body[0];
    g_burst.count = body[1];
    g_burst.gapMs = body[2];
    g_burst.retries = body[3];
    g_burst.len = body[4];
    for (size_t i = 0; i < g_burst.len; i++) {
        g_burst.frame[i] = i < frameLen ? body[PEER_SEND_SZ + i] : (uint8_t)i;
    }
    g_acked = 0;
    g_pending = 0;
    g_failed = 0;

    return WHAL_SUCCESS;
}

static void Peer_RunBurst(void)
{
    for (uint8_t i = 0; i < g_burst.count; i++) {
        if (!Peer_Transmit(g_burst.frame, g_burst.len, g_burst.retries)) {
            g_failed |= 1UL << i;
        } else if (g_txAcked) {
            g_acked |= 1UL << i;
            g_pending |= g_txPending ? 1UL << i : 0;
        }
        g_burst.frame[PEER_SEQ_POS]++;
        Board_WaitMs(g_burst.gapMs);
    }
    g_burst.count = 0;
}

/* Run the command in g_cmd and build its reply. */
static void Peer_Run(uint8_t cmd, uint8_t id)
{
    const uint8_t *body = &g_cmd[PEER_BODY_POS];
    size_t bodyLen = g_cmdLen - PEER_BODY_POS;
    uint8_t *reply = &g_reply[PEER_BODY_POS];
    whal_Error err = WHAL_EINVAL;

    Peer_PutCommand(g_reply, PEER_ADDR, cmd | PEER_REPLY, id);

    switch (cmd) {
    case PEER_CMD_PING:
        reply[0] = PEER_VERSION;
        g_replyLen = PEER_BODY_POS + PEER_PING_REPLY_SZ;
        return;
    case PEER_CMD_REPORT:
        Peer_StoreLe32(&reply[0], g_acked);
        Peer_StoreLe32(&reply[4], g_pending);
        Peer_StoreLe32(&reply[8], g_failed);
        reply[12] = g_heard;
        reply[13] = g_lastLen;
        Peer_StoreLe16(&reply[14], g_lastSum);
        g_replyLen = PEER_BODY_POS + PEER_REPORT_REPLY_SZ;
        return;
    case PEER_CMD_CONFIG:
        if (bodyLen == PEER_CONFIG_SZ) {
            err = Peer_Configure(body[0]);
        }
        break;
    case PEER_CMD_SEND:
        err = Peer_LoadBurst(body, bodyLen);
        break;
    default:
        break;
    }

    reply[0] = err != WHAL_SUCCESS;
    g_replyLen = PEER_BODY_POS + PEER_ERROR_REPLY_SZ;
}

void main(void)
{
    uint32_t burstStart = 0;
    uint8_t lastId = 0;

    if (Board_Init() != WHAL_SUCCESS)
        goto loop;

    if (Peer_Setup() != WHAL_SUCCESS)
        goto loop;

    whal_Gpio_Set(BOARD_GPIO_DEV, BOARD_LED_PIN, BOARD_LED_ON);

    while (1) {
        bool cmdReady = g_cmdReady;
        bool newCmd = cmdReady && (g_cmd[PEER_CMD_POS] == PEER_CMD_PING ||
                                   g_cmd[PEER_ID_POS] != lastId);

        if (g_burst.count > 0 &&
            (newCmd || g_tick - burstStart >= g_burst.delayMs)) {
            Peer_RunBurst();
            continue;
        }

        if (!cmdReady) {
            Board_WaitMs(1);
            continue;
        }

        if (newCmd) {
            lastId = g_cmd[PEER_ID_POS];
            Peer_Run(g_cmd[PEER_CMD_POS], lastId);
            burstStart = g_tick;
        }
        g_cmdReady = false;
        Peer_Transmit(g_reply, g_replyLen, 0);
    }

loop:
    while (1);
}
