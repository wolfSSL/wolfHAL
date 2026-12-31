/* test_ieee802154_peer.c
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
 * IEEE 802.15.4 tests that need a second board.
 *
 * The second board runs the firmware in tests/peer/ieee802154, which follows
 * the commands in ieee802154_peer.h.
 */

#include <stdint.h>
#include <stdbool.h>
#include <wolfHAL/wolfHAL.h>
#include <wolfHAL/endian.h>
#include <wolfHAL/ieee802154/ieee802154.h>
#include "wolfHAL_board.h"
#include "test.h"
#include "ieee802154_peer.h"

#define TEST_CMD_TRIES      60
#define TEST_REPLY_MS       50
#define TEST_BUSY_MS        100
#define TEST_TX_MS          500
#define TEST_START_MS       200
#define TEST_BURST_MS       1000
#define TEST_OP_GAP_MS      3
#define TEST_FRAME_MS       6
#define TEST_ED_US          512
#define TEST_RETRIES        7
#define TEST_NO_ACK_FRAMES  8
#define TEST_RSSI_MIN       (-100)
#define TEST_RSSI_MAX       20
#define TEST_MAX_HDR_SZ     23

#define TEST_FCF_COMMAND    (PEER_FCF_COMMAND | PEER_FCF_PAN_COMP)
#define TEST_FCF_DATA       (PEER_FCF_DATA | PEER_FCF_PAN_COMP)

#define COMMAND_ASSOC_REQUEST 0x01
#define COMMAND_DATA_REQUEST  0x04

typedef struct {
    volatile bool done;
    volatile uint8_t cmd;
    volatile uint8_t id;
    uint8_t body[PEER_REPORT_REPLY_SZ];
    size_t bodyLen;
} Reply;

typedef struct {
    volatile bool done;
    volatile whal_Ieee802154_TxStatus status;
    uint8_t ack[WHAL_IEEE802154_EXT_ADDR_SZ];
    volatile size_t ackLen;
} TxResult;

const Peer_Addr g_peerBoardShort = {
    2, { (uint8_t)PEER_BOARD_ADDR, (uint8_t)(PEER_BOARD_ADDR >> 8) },
};
const Peer_Addr g_peerBoardExt = { 8, PEER_BOARD_EXT_ADDR };
const Peer_Addr g_peerShort = {
    2, { (uint8_t)PEER_ADDR, (uint8_t)(PEER_ADDR >> 8) },
};
const Peer_Addr g_peerExt = { 8, PEER_EXT_ADDR };

static const Peer_Addr g_broadcast = { 2, { 0xFF, 0xFF } };
static const Peer_Addr g_otherShort = { 2, { 0x55, 0x0A } };
static const Peer_Addr g_otherExt = {
    8, { 0x55, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02 },
};

Peer_RxLog g_peerRx;
bool g_peerFound;

static Reply g_reply;
static TxResult g_tx;
static uint8_t g_cmdId;
static volatile uint32_t g_opsDone;

static void Test_RxIndication(void *ctx, const whal_Ieee802154_RxInfo *rx)
{
    const uint8_t *f = rx->frame;
    size_t i;
    (void)ctx;

    if (Peer_IsCommand(f, rx->len)) {
        if (g_reply.done || f[PEER_CMD_POS] != (g_reply.cmd | PEER_REPLY) ||
            f[PEER_ID_POS] != g_reply.id) {
            return;
        }
        g_reply.bodyLen = rx->len - PEER_BODY_POS;
        for (i = 0; i < g_reply.bodyLen && i < sizeof(g_reply.body); i++) {
            g_reply.body[i] = f[PEER_BODY_POS + i];
        }
        g_reply.done = true;
        return;
    }

    if ((f[0] & PEER_FCF_TYPE_Msk) <= PEER_FCF_COMMAND &&
        !Peer_IsOnPan(f, rx->len)) {
        return;
    }

    for (i = 0; i < rx->len; i++) {
        g_peerRx.frame[i] = f[i];
    }
    g_peerRx.len = rx->len;
    g_peerRx.rssi = rx->rssi;
    g_peerRx.lqi = rx->lqi;
    g_peerRx.ackFramePending = rx->ackFramePending;
    if (rx->len > PEER_SEQ_POS && f[PEER_SEQ_POS] < PEER_BURST_MAX) {
        g_peerRx.seqMask |= 1UL << f[PEER_SEQ_POS];
    }
    g_peerRx.count++;
}

static void Test_TxConfirm(void *ctx, const whal_Ieee802154_TxInfo *tx)
{
    (void)ctx;

    for (size_t i = 0; i < tx->ackLen && i < sizeof(g_tx.ack); i++) {
        g_tx.ack[i] = tx->ack[i];
    }
    g_tx.ackLen = tx->ackLen;
    g_tx.status = tx->status;
    g_tx.done = true;
    g_opsDone++;
}

static void Test_CcaConfirm(void *ctx, bool busy)
{
    (void)ctx;
    (void)busy;

    g_opsDone++;
}

static void Test_EdConfirm(void *ctx, int8_t maxRssi)
{
    (void)ctx;
    (void)maxRssi;

    g_opsDone++;
}

static const whal_Ieee802154_Callbacks g_testCb = {
    .RxIndication = Test_RxIndication,
    .TxConfirm = Test_TxConfirm,
    .CcaConfirm = Test_CcaConfirm,
    .EdConfirm = Test_EdConfirm,
};

static bool Test_SetAttr(whal_Ieee802154_Attr attr, whal_Ieee802154_AttrVal val)
{
    return whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV, attr, &val) ==
           WHAL_SUCCESS;
}

/* Transmit once the receiver is free and wait for the result in g_tx. */
static bool Test_Transmit(const uint8_t *frame, size_t len, uint8_t retries)
{
    const whal_Ieee802154_TxCfg txCfg = {
        .csmaCa = true,
        .maxCsmaBackoffs = 5,
        .minBe = 3,
        .maxBe = 5,
        .maxFrameRetries = retries,
    };
    whal_Error err = WHAL_ENOTREADY;

    g_tx.done = false;
    for (int i = 0; i < TEST_BUSY_MS && err == WHAL_ENOTREADY; i++) {
        err = whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame, len,
                                       &txCfg);
        if (err == WHAL_ENOTREADY) {
            Board_WaitMs(1);
        }
    }
    if (err) {
        return false;
    }

    for (int i = 0; i < TEST_TX_MS && !g_tx.done; i++) {
        Board_WaitMs(1);
    }
    return g_tx.done;
}

/* Send a command until the peer replies with replyLen bytes. */
static bool Test_Command(uint8_t cmd, const uint8_t *body, size_t bodyLen,
                         size_t replyLen)
{
    uint8_t frame[WHAL_IEEE802154_FRAME_MAX];

    g_cmdId++;
    Peer_PutCommand(frame, PEER_BOARD_ADDR, cmd, g_cmdId);
    for (size_t i = 0; i < bodyLen; i++) {
        frame[PEER_BODY_POS + i] = body[i];
    }

    g_reply.cmd = cmd;
    g_reply.id = g_cmdId;
    g_reply.done = false;

    for (int i = 0; i < TEST_CMD_TRIES; i++) {
        if (!Test_Transmit(frame, PEER_BODY_POS + bodyLen, 0)) {
            return false;
        }
        for (int ms = 0; ms < TEST_REPLY_MS; ms++) {
            if (g_reply.done) {
                return g_reply.bodyLen == replyLen;
            }
            Board_WaitMs(1);
        }
    }
    return false;
}

bool Peer_Config(bool promiscuous)
{
    uint8_t body[PEER_CONFIG_SZ] = { promiscuous };

    return Test_Command(PEER_CMD_CONFIG, body, sizeof(body),
                        PEER_ERROR_REPLY_SZ) && g_reply.body[0] == 0;
}

bool Peer_Send(const Peer_Burst *burst)
{
    uint8_t body[PEER_BODY_MAX];

    if (PEER_SEND_SZ + burst->frameLen > sizeof(body)) {
        return false;
    }

    body[0] = TEST_START_MS;
    body[1] = burst->count;
    body[2] = burst->gapMs;
    body[3] = burst->retries;
    body[4] = (uint8_t)burst->len;
    for (size_t i = 0; i < burst->frameLen; i++) {
        body[PEER_SEND_SZ + i] = burst->frame[i];
    }

    g_peerRx.count = 0;
    g_peerRx.seqMask = 0;

    return Test_Command(PEER_CMD_SEND, body, PEER_SEND_SZ + burst->frameLen,
                        PEER_ERROR_REPLY_SZ) && g_reply.body[0] == 0;
}

bool Peer_GetReport(Peer_Report *report)
{
    const uint8_t *body = g_reply.body;

    if (!Test_Command(PEER_CMD_REPORT, NULL, 0, PEER_REPORT_REPLY_SZ)) {
        return false;
    }

    report->acked = whal_LoadLe32(&body[0]);
    report->pending = whal_LoadLe32(&body[4]);
    report->failed = whal_LoadLe32(&body[8]);
    report->heard = body[12];
    report->lastLen = body[13];
    report->lastSum = Peer_LoadLe16(&body[14]);
    return true;
}

static bool Test_InitRadio(void)
{
    static const whal_Ieee802154_AttrVal extAddr = {
        .bytes = PEER_BOARD_EXT_ADDR,
    };

    if (whal_Ieee802154_Deinit(BOARD_IEEE802154_DEV) != WHAL_SUCCESS ||
        whal_Ieee802154_Init(BOARD_IEEE802154_DEV) != WHAL_SUCCESS) {
        return false;
    }
    Board_Ieee802154SetCallbacks(&g_testCb, NULL);

    return Test_SetAttr(WHAL_IEEE802154_ATTR_CHANNEL,
                        (whal_Ieee802154_AttrVal){ .u8 = PEER_CHANNEL }) &&
           Test_SetAttr(WHAL_IEEE802154_ATTR_TX_POWER,
                        (whal_Ieee802154_AttrVal){ .i8 = PEER_TX_POWER_DBM }) &&
           Test_SetAttr(WHAL_IEEE802154_ATTR_PAN_ID,
                        (whal_Ieee802154_AttrVal){ .u16 = PEER_PAN_ID }) &&
           Test_SetAttr(WHAL_IEEE802154_ATTR_SHORT_ADDR,
                        (whal_Ieee802154_AttrVal){ .u16 = PEER_BOARD_ADDR }) &&
           Test_SetAttr(WHAL_IEEE802154_ATTR_EXT_ADDR, extAddr) &&
           Test_SetAttr(WHAL_IEEE802154_ATTR_RX_ON_WHEN_IDLE,
                        (whal_Ieee802154_AttrVal){ .u8 = 1 });
}

bool Peer_Reset(void)
{
    return Test_InitRadio() && Peer_Config(false);
}

size_t Peer_PutHeader(uint8_t *frame, uint16_t fcf, const Peer_Addr *dst,
                      const Peer_Addr *src)
{
    size_t len = PEER_PAN_POS;
    size_t i;

    fcf |= (dst->len == 2 ? PEER_FCF_SHORT : PEER_FCF_EXT) << PEER_FCF_DST_Pos;
    fcf |= (src->len == 2 ? PEER_FCF_SHORT : PEER_FCF_EXT) << PEER_FCF_SRC_Pos;

    Peer_StoreLe16(frame, fcf);
    frame[PEER_SEQ_POS] = 0;
    Peer_StoreLe16(&frame[len], PEER_PAN_ID);
    len += 2;
    for (i = 0; i < dst->len; i++) {
        frame[len++] = dst->bytes[i];
    }
    if (!(fcf & PEER_FCF_PAN_COMP)) {
        Peer_StoreLe16(&frame[len], PEER_PAN_ID);
        len += 2;
    }
    for (i = 0; i < src->len; i++) {
        frame[len++] = src->bytes[i];
    }

    return len;
}

/* Data frame filled up to len with each byte's index, as the peer does. */
static size_t Test_BuildData(uint8_t *frame, const Peer_Addr *dst,
                             const Peer_Addr *src, bool ackRequest, size_t len)
{
    size_t hdrLen = Peer_PutHeader(frame, PEER_FCF_DATA | PEER_FCF_PAN_COMP |
                                   (ackRequest ? PEER_FCF_ACK_REQ : 0),
                                   dst, src);

    for (size_t i = hdrLen; i < len; i++) {
        frame[i] = (uint8_t)i;
    }
    return hdrLen;
}

static void Test_Ieee802154Peer_Found(void)
{
    WHAL_ASSERT_EQ(Test_InitRadio(), true);
    if (!Test_Command(PEER_CMD_PING, NULL, 0, PEER_PING_REPLY_SZ)) {
        whal_Test_Printf("  no answer from the peer on channel %d\n",
                         PEER_CHANNEL);
        WHAL_ASSERT_EQ(g_reply.done, true);
    }
    WHAL_ASSERT_EQ(g_reply.body[0], PEER_VERSION);
    g_peerFound = true;
}

static void Test_Ieee802154Peer_Receive(void)
{
    static const struct {
        const Peer_Addr *dst;
        const Peer_Addr *src;
        bool ackRequest;
        uint8_t count;
        size_t len;
    } cases[] = {
        { &g_peerBoardShort, &g_peerShort, true, 3, 16 },
        { &g_peerBoardExt, &g_peerExt, true, 3, 32 },
        { &g_peerBoardShort, &g_peerShort, true, 3, WHAL_IEEE802154_FRAME_MAX },
        { &g_broadcast, &g_peerShort, false, TEST_NO_ACK_FRAMES, 16 },
    };
    uint8_t frame[WHAL_IEEE802154_FRAME_MAX];
    Peer_Report report;

    if (!g_peerFound) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(Peer_Reset(), true);

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        size_t hdrLen = Test_BuildData(frame, cases[i].dst, cases[i].src,
                                       cases[i].ackRequest, cases[i].len);
        Peer_Burst burst = {
            .frame = frame,
            .frameLen = hdrLen,
            .len = cases[i].len,
            .count = cases[i].count,
            .retries = TEST_RETRIES,
        };

        WHAL_ASSERT_EQ(Peer_Send(&burst), true);
        WHAL_ASSERT_EQ(Peer_GetReport(&report), true);
        WHAL_ASSERT_EQ(report.failed, 0);

        if (cases[i].ackRequest) {
            WHAL_ASSERT_EQ(report.acked, WHAL_BITMASK(cases[i].count));
            WHAL_ASSERT_EQ(g_peerRx.seqMask, WHAL_BITMASK(cases[i].count));
            WHAL_ASSERT_EQ(report.pending, 0);
            WHAL_ASSERT_EQ(g_peerRx.ackFramePending, false);
        } else {
            WHAL_ASSERT_EQ(report.acked, 0);
            WHAL_ASSERT_EQ(g_peerRx.count >= 2, true);
        }

        frame[PEER_SEQ_POS] = g_peerRx.frame[PEER_SEQ_POS];
        WHAL_ASSERT_EQ(g_peerRx.len, cases[i].len);
        WHAL_ASSERT_MEM_EQ(g_peerRx.frame, frame, cases[i].len);
        WHAL_ASSERT_EQ(g_peerRx.rssi > TEST_RSSI_MIN, true);
        WHAL_ASSERT_EQ(g_peerRx.rssi < TEST_RSSI_MAX, true);
    }

    whal_Test_Printf("  peer at %d dBm, LQI %d\n", g_peerRx.rssi, g_peerRx.lqi);
}

static void Test_Ieee802154Peer_TransmitAck(void)
{
    static const struct {
        const Peer_Addr *dst;
        const Peer_Addr *src;
        size_t len;
    } cases[] = {
        { &g_peerShort, &g_peerBoardShort, 16 },
        { &g_peerExt, &g_peerBoardExt, 32 },
        { &g_peerShort, &g_peerBoardShort, WHAL_IEEE802154_FRAME_MAX },
    };
    uint8_t frame[WHAL_IEEE802154_FRAME_MAX];
    Peer_Report report;

    if (!g_peerFound) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(Peer_Reset(), true);

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Test_BuildData(frame, cases[i].dst, cases[i].src, true, cases[i].len);
        frame[PEER_SEQ_POS] = (uint8_t)(0xA0 + i);

        WHAL_ASSERT_EQ(Peer_Config(false), true);
        WHAL_ASSERT_EQ(Test_Transmit(frame, cases[i].len, TEST_RETRIES), true);
        WHAL_ASSERT_EQ(g_tx.status, WHAL_IEEE802154_TX_SUCCESS);
        WHAL_ASSERT_EQ(g_tx.ackLen, 3);
        WHAL_ASSERT_EQ(g_tx.ack[0] & PEER_FCF_TYPE_Msk, PEER_FCF_ACK);
        WHAL_ASSERT_EQ(g_tx.ack[PEER_SEQ_POS], frame[PEER_SEQ_POS]);

        WHAL_ASSERT_EQ(Peer_GetReport(&report), true);
        WHAL_ASSERT_EQ(report.heard >= 1, true);
        WHAL_ASSERT_EQ(report.lastLen, cases[i].len);
        WHAL_ASSERT_EQ(report.lastSum, Peer_Checksum(frame, cases[i].len));
    }
}

/* A promiscuous peer hears every attempt and acknowledges none. */
static void Test_Ieee802154Peer_TransmitRetries(void)
{
    const uint8_t retries = 3;
    uint8_t frame[16];
    Peer_Report report;
    uint32_t caps = 0;

    if (!g_peerFound) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(whal_Ieee802154_GetCaps(BOARD_IEEE802154_DEV, &caps),
                   WHAL_SUCCESS);
    if (!(caps & WHAL_IEEE802154_CAP_RETRANSMIT)) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(Peer_Reset(), true);
    WHAL_ASSERT_EQ(Peer_Config(true), true);

    Test_BuildData(frame, &g_peerShort, &g_peerBoardShort, true, sizeof(frame));
    WHAL_ASSERT_EQ(Test_Transmit(frame, sizeof(frame), retries), true);
    WHAL_ASSERT_EQ(g_tx.status, WHAL_IEEE802154_TX_NO_ACK);

    WHAL_ASSERT_EQ(Peer_GetReport(&report), true);
    whal_Test_Printf("  peer heard %d of %d attempts\n", report.heard,
                     retries + 1);
    WHAL_ASSERT_EQ(report.heard >= 2, true);
    WHAL_ASSERT_EQ(report.heard <= retries + 1, true);
}

static void Test_Ieee802154Peer_PendingTable(void)
{
    static const Peer_Addr listedShort = { 2, { 0x34, 0x12 } };
    static const Peer_Addr listedExt = {
        8, { 0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE },
    };
    static const struct {
        const Peer_Addr *dst;
        const Peer_Addr *src;
        uint16_t fcf;
        uint8_t payload;
        bool tableOn;
        bool pending;
    } cases[] = {
        { &g_peerBoardShort, &listedShort, TEST_FCF_COMMAND,
          COMMAND_DATA_REQUEST, true, true },
        { &g_peerBoardShort, &g_otherShort, TEST_FCF_COMMAND,
          COMMAND_DATA_REQUEST, true, false },
        { &g_peerBoardShort, &listedExt, TEST_FCF_COMMAND,
          COMMAND_DATA_REQUEST, true, true },
        { &g_peerBoardShort, &g_otherExt, TEST_FCF_COMMAND,
          COMMAND_DATA_REQUEST, true, false },
        { &g_peerBoardExt, &listedShort, TEST_FCF_COMMAND,
          COMMAND_DATA_REQUEST, true, true },
        { &g_peerBoardExt, &listedExt, TEST_FCF_COMMAND,
          COMMAND_DATA_REQUEST, true, true },
        { &g_peerBoardShort, &listedShort, PEER_FCF_COMMAND,
          COMMAND_DATA_REQUEST, true, true },
        { &g_peerBoardExt, &g_otherExt, PEER_FCF_COMMAND,
          COMMAND_DATA_REQUEST, true, false },
        { &g_peerBoardShort, &g_otherShort, TEST_FCF_COMMAND,
          COMMAND_DATA_REQUEST, false, true },
        { &g_peerBoardShort, &listedShort, TEST_FCF_COMMAND,
          COMMAND_ASSOC_REQUEST, true, false },
        { &g_peerBoardShort, &listedShort, TEST_FCF_DATA,
          COMMAND_DATA_REQUEST, true, false },
        { &g_peerBoardShort, &listedExt, TEST_FCF_DATA,
          COMMAND_DATA_REQUEST, true, false },
        { &g_peerBoardShort, &listedShort, TEST_FCF_DATA,
          COMMAND_DATA_REQUEST, false, false },
    };
    uint8_t frame[TEST_MAX_HDR_SZ + 1];
    Peer_Report report;
    uint32_t caps = 0;

    if (!g_peerFound) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(whal_Ieee802154_GetCaps(BOARD_IEEE802154_DEV, &caps),
                   WHAL_SUCCESS);
    if (!(caps & WHAL_IEEE802154_CAP_PENDING_TABLE)) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(Peer_Reset(), true);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddShort(
                       BOARD_IEEE802154_DEV, Peer_LoadLe16(listedShort.bytes)),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddExtended(BOARD_IEEE802154_DEV,
                                                           listedExt.bytes),
                   WHAL_SUCCESS);

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        size_t len = Peer_PutHeader(frame, cases[i].fcf | PEER_FCF_ACK_REQ,
                                    cases[i].dst, cases[i].src);
        Peer_Burst burst = {
            .frame = frame,
            .frameLen = len + 1,
            .len = len + 1,
            .count = 1,
            .retries = TEST_RETRIES,
        };

        frame[len] = cases[i].payload;
        WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableEnable(BOARD_IEEE802154_DEV,
                                                          cases[i].tableOn),
                       WHAL_SUCCESS);
        WHAL_ASSERT_EQ(Peer_Send(&burst), true);
        WHAL_ASSERT_EQ(Peer_GetReport(&report), true);
        WHAL_ASSERT_EQ(report.acked, 1);
        WHAL_ASSERT_EQ(g_peerRx.count >= 1, true);
        if (report.pending != cases[i].pending ||
            g_peerRx.ackFramePending != cases[i].pending) {
            whal_Test_Printf("  case %d\n", (int)i);
        }
        WHAL_ASSERT_EQ(report.pending, cases[i].pending);
        WHAL_ASSERT_EQ(g_peerRx.ackFramePending, cases[i].pending);
    }
}

static void Test_Ieee802154Peer_Promiscuous(void)
{
    static const struct {
        const Peer_Addr *dst;
        bool promiscuous;
        bool delivered;
        bool acked;
    } cases[] = {
        { &g_peerBoardShort, true, true, false },
        { &g_otherShort, true, true, false },
        { &g_peerBoardShort, false, true, true },
        { &g_otherShort, false, false, false },
    };
    uint8_t frame[16];
    Peer_Report report;
    uint32_t caps = 0;

    if (!g_peerFound) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(whal_Ieee802154_GetCaps(BOARD_IEEE802154_DEV, &caps),
                   WHAL_SUCCESS);
    if (!(caps & WHAL_IEEE802154_CAP_PROMISCUOUS)) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(Peer_Reset(), true);

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        size_t hdrLen = Test_BuildData(frame, cases[i].dst, &g_peerShort, true,
                                       sizeof(frame));
        Peer_Burst burst = {
            .frame = frame,
            .frameLen = hdrLen,
            .len = sizeof(frame),
            .count = TEST_NO_ACK_FRAMES,
        };

        WHAL_ASSERT_EQ(Test_SetAttr(WHAL_IEEE802154_ATTR_PROMISCUOUS,
                                    (whal_Ieee802154_AttrVal){
                                        .u8 = cases[i].promiscuous,
                                    }), true);
        WHAL_ASSERT_EQ(Peer_Send(&burst), true);
        WHAL_ASSERT_EQ(Peer_GetReport(&report), true);
        WHAL_ASSERT_EQ(report.acked != 0, cases[i].acked);
        WHAL_ASSERT_EQ(g_peerRx.count != 0, cases[i].delivered);
    }
}

/* TX power and CCA settings leave the receiver running. */
static void Test_Ieee802154Peer_SetAttrWhileReceiving(void)
{
    static const whal_Ieee802154_AttrVal power = { .i8 = PEER_TX_POWER_DBM };
    static const whal_Ieee802154_AttrVal mode = {
        .u8 = WHAL_IEEE802154_CCA_MODE_ED,
    };
    uint8_t frame[64];
    size_t hdrLen = Test_BuildData(frame, &g_peerBoardShort, &g_peerShort, true,
                                   sizeof(frame));
    Peer_Burst burst = {
        .frame = frame,
        .frameLen = hdrLen,
        .len = sizeof(frame),
        .count = PEER_BURST_MAX,
        .retries = TEST_RETRIES,
    };
    Peer_Report report;
    uint32_t start;

    if (!g_peerFound) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(Peer_Reset(), true);
    WHAL_ASSERT_EQ(Peer_Send(&burst), true);

    start = g_tick;
    while (g_peerRx.seqMask != WHAL_BITMASK(PEER_BURST_MAX) &&
           g_tick - start < TEST_BURST_MS) {
        WHAL_ASSERT_EQ(Test_SetAttr(WHAL_IEEE802154_ATTR_TX_POWER, power),
                       true);
        WHAL_ASSERT_EQ(Test_SetAttr(WHAL_IEEE802154_ATTR_CCA_MODE, mode), true);
    }

    WHAL_ASSERT_EQ(Peer_GetReport(&report), true);
    WHAL_ASSERT_EQ(report.acked, WHAL_BITMASK(PEER_BURST_MAX));
    WHAL_ASSERT_EQ(g_peerRx.seqMask, WHAL_BITMASK(PEER_BURST_MAX));
}

static whal_Error Test_StartOp(uint32_t n, uint32_t caps)
{
    static const whal_Ieee802154_TxCfg txCfg = { 0 };
    uint8_t frame[16];

    if (n % 3 == 1 && (caps & WHAL_IEEE802154_CAP_CCA)) {
        return whal_Ieee802154_Cca(BOARD_IEEE802154_DEV);
    }
    if (n % 3 == 2 && (caps & WHAL_IEEE802154_CAP_ENERGY_DETECT)) {
        return whal_Ieee802154_EnergyDetect(BOARD_IEEE802154_DEV, TEST_ED_US);
    }
    Test_BuildData(frame, &g_broadcast, &g_peerBoardShort, false,
                   sizeof(frame));
    return whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame, sizeof(frame),
                                    &txCfg);
}

/* Start operations during a burst without losing arriving frames. */
static void Test_OperateDuringBurst(bool ackRequest, uint32_t caps)
{
    uint8_t frame[64];
    size_t hdrLen = Test_BuildData(frame, &g_peerBoardShort, &g_peerShort,
                                   ackRequest, sizeof(frame));
    Peer_Burst burst = {
        .frame = frame,
        .frameLen = hdrLen,
        .len = sizeof(frame),
        .count = PEER_BURST_MAX,
        .retries = TEST_RETRIES,
    };
    Peer_Report report;
    uint32_t started = 0;
    uint32_t refused = 0;
    uint32_t kept = 0;
    uint32_t start;

    WHAL_ASSERT_EQ(Peer_Reset(), true);
    WHAL_ASSERT_EQ(Peer_Send(&burst), true);

    start = g_tick;
    g_opsDone = 0;
    while (!(g_peerRx.seqMask & (1UL << (PEER_BURST_MAX - 1))) &&
           g_tick - start < TEST_BURST_MS) {
        uint32_t count = g_peerRx.count;
        whal_Error err = Test_StartOp(started + refused, caps);

        if (err == WHAL_ENOTREADY) {
            refused++;
            Board_WaitMs(TEST_FRAME_MS);
            kept += g_peerRx.count != count;
        } else {
            WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
            started++;
            for (int i = 0; i < TEST_TX_MS && g_opsDone != started; i++) {
                Board_WaitMs(1);
            }
            WHAL_ASSERT_EQ(g_opsDone, started);
        }
        Board_WaitMs(TEST_OP_GAP_MS);
    }

    WHAL_ASSERT_EQ(Peer_GetReport(&report), true);
    whal_Test_Printf("  ACKs %d: %d started, %d refused, %d frames kept\n",
                     ackRequest, (int)started, (int)refused, (int)kept);
    WHAL_ASSERT_EQ(report.acked != 0, ackRequest);
    WHAL_ASSERT_EQ(report.acked & ~g_peerRx.seqMask, 0);
    WHAL_ASSERT_EQ(started > 0, true);
    WHAL_ASSERT_EQ(refused > 0, true);
    WHAL_ASSERT_EQ(kept > 0, true);
}

static void Test_Ieee802154Peer_OperateWhileReceiving(void)
{
    uint32_t caps = 0;

    if (!g_peerFound) {
        WHAL_SKIP();
    }
    WHAL_ASSERT_EQ(whal_Ieee802154_GetCaps(BOARD_IEEE802154_DEV, &caps),
                   WHAL_SUCCESS);

    Test_OperateDuringBurst(false, caps);
    if (!g_whalTestCurFailed) {
        Test_OperateDuringBurst(true, caps);
    }
}

void whal_Test_Ieee802154_Peer(void)
{
    WHAL_TEST_SUITE_START("ieee802154_peer");
    WHAL_TEST(Test_Ieee802154Peer_Found);
    WHAL_TEST(Test_Ieee802154Peer_Receive);
    WHAL_TEST(Test_Ieee802154Peer_TransmitAck);
    WHAL_TEST(Test_Ieee802154Peer_TransmitRetries);
    WHAL_TEST(Test_Ieee802154Peer_PendingTable);
    WHAL_TEST(Test_Ieee802154Peer_Promiscuous);
    WHAL_TEST(Test_Ieee802154Peer_SetAttrWhileReceiving);
    WHAL_TEST(Test_Ieee802154Peer_OperateWhileReceiving);
    WHAL_TEST_SUITE_END();

    Board_Ieee802154SetCallbacks(NULL, NULL);
}
