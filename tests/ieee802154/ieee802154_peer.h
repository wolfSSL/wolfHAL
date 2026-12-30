/* ieee802154_peer.h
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

#ifndef IEEE802154_PEER_H
#define IEEE802154_PEER_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <wolfHAL/ieee802154/ieee802154.h>

/*
 * Commands between the IEEE 802.15.4 peer tests and the peer firmware in
 * tests/peer/ieee802154.
 *
 * Commands and replies are broadcast data frames on PEER_PAN_ID that request no
 * ACK: a PEER_HDR_SZ byte MAC header, 'w', 'P', the command, an id and a body.
 * A reply has PEER_REPLY set in the command and the same id. The peer answers a
 * repeated id with the same reply and does not run the command again, except
 * for PING, which always runs.
 *
 * Bodies, with sizes in bytes and multi-byte values little endian:
 *
 *   PING    none
 *     reply version (1)
 *   CONFIG  promiscuous (1)
 *     reply error (1)
 *   SEND    delay ms (1), count (1), gap ms (1), retries (1), length (1), frame
 *     reply error (1)
 *   REPORT  none
 *     reply acked (4), pending (4), failed (4), heard (1), last length (1),
 *           last checksum (2)
 *
 * CONFIG clears the heard, last length and last checksum values. SEND replies,
 * waits for the delay or the next command, then transmits count copies of the
 * frame, adding one to the sequence number in byte 2 each time. A frame shorter
 * than length is filled with each byte's index. The next command is answered
 * once SEND has finished. In acked, pending and failed, bit n stands for copy
 * n: an ACK arrived, that ACK had Frame Pending set, the copy was never
 * transmitted.
 */

#define PEER_VERSION        1
#define PEER_CHANNEL        25
#define PEER_TX_POWER_DBM   0
#define PEER_PAN_ID         0xBEE5
#define PEER_BOARD_ADDR     0x0A01
#define PEER_ADDR           0x0A02
#define PEER_BROADCAST      0xFFFF

/* Extended addresses in over-the-air order. */
#define PEER_BOARD_EXT_ADDR { 0x01, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02 }
#define PEER_EXT_ADDR       { 0x02, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02 }

#define PEER_MAGIC0         'w'
#define PEER_MAGIC1         'P'

#define PEER_CMD_PING       1
#define PEER_CMD_CONFIG     2
#define PEER_CMD_SEND       3
#define PEER_CMD_REPORT     4
#define PEER_REPLY          0x80

/* Positions in a command frame. */
#define PEER_SEQ_POS        2
#define PEER_PAN_POS        3
#define PEER_HDR_SZ         9
#define PEER_CMD_POS        (PEER_HDR_SZ + 2)
#define PEER_ID_POS         (PEER_HDR_SZ + 3)
#define PEER_BODY_POS       (PEER_HDR_SZ + 4)
#define PEER_BODY_MAX       (WHAL_IEEE802154_FRAME_MAX - PEER_BODY_POS)

#define PEER_PING_REPLY_SZ   1
#define PEER_CONFIG_SZ       1
#define PEER_ERROR_REPLY_SZ  1
#define PEER_SEND_SZ         5
#define PEER_REPORT_REPLY_SZ 16

#define PEER_BURST_MAX      31

/* Frame control field. */
#define PEER_FCF_TYPE_Msk   0x0007
#define PEER_FCF_DATA       0x0001
#define PEER_FCF_ACK        0x0002
#define PEER_FCF_COMMAND    0x0003
#define PEER_FCF_PENDING    0x0010
#define PEER_FCF_ACK_REQ    0x0020
#define PEER_FCF_PAN_COMP   0x0040
#define PEER_FCF_DST_Pos    10
#define PEER_FCF_SRC_Pos    14
#define PEER_FCF_SHORT      2u
#define PEER_FCF_EXT        3u

static inline uint16_t Peer_LoadLe16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static inline void Peer_StoreLe16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static inline void Peer_StoreLe32(uint8_t *p, uint32_t v)
{
    Peer_StoreLe16(p, (uint16_t)v);
    Peer_StoreLe16(p + 2, (uint16_t)(v >> 16));
}

/* Fletcher-16. */
static inline uint16_t Peer_Checksum(const uint8_t *data, size_t len)
{
    uint32_t a = 0;
    uint32_t b = 0;

    for (size_t i = 0; i < len; i++) {
        a = (a + data[i]) % 255;
        b = (b + a) % 255;
    }
    return (uint16_t)((b << 8) | a);
}

/* Fill in everything before the body of a command or reply. */
static inline void Peer_PutCommand(uint8_t *frame, uint16_t src, uint8_t cmd,
                                   uint8_t id)
{
    Peer_StoreLe16(frame, PEER_FCF_DATA | PEER_FCF_PAN_COMP |
                          (PEER_FCF_SHORT << PEER_FCF_DST_Pos) |
                          (PEER_FCF_SHORT << PEER_FCF_SRC_Pos));
    frame[PEER_SEQ_POS] = id;
    Peer_StoreLe16(&frame[PEER_PAN_POS], PEER_PAN_ID);
    Peer_StoreLe16(&frame[5], PEER_BROADCAST);
    Peer_StoreLe16(&frame[7], src);
    frame[PEER_HDR_SZ] = PEER_MAGIC0;
    frame[PEER_HDR_SZ + 1] = PEER_MAGIC1;
    frame[PEER_CMD_POS] = cmd;
    frame[PEER_ID_POS] = id;
}

static inline bool Peer_IsOnPan(const uint8_t *frame, size_t len)
{
    return len >= PEER_HDR_SZ &&
           Peer_LoadLe16(&frame[PEER_PAN_POS]) == PEER_PAN_ID;
}

static inline bool Peer_IsCommand(const uint8_t *frame, size_t len)
{
    return len >= PEER_BODY_POS && Peer_IsOnPan(frame, len) &&
           frame[PEER_HDR_SZ] == PEER_MAGIC0 &&
           frame[PEER_HDR_SZ + 1] == PEER_MAGIC1;
}

/*
 * Test board side, defined in test_ieee802154_peer.c.
 */

/*
 * @brief Address in over-the-air order. len is 2 or 8.
 */
typedef struct {
    size_t len;
    uint8_t bytes[WHAL_IEEE802154_EXT_ADDR_SZ];
} Peer_Addr;

/*
 * @brief Frames for the peer to transmit.
 */
typedef struct {
    const uint8_t *frame;
    size_t frameLen; /* Bytes at frame */
    size_t len;      /* Length on air; the peer fills in the rest */
    uint8_t count;   /* 1-PEER_BURST_MAX */
    uint8_t gapMs;
    uint8_t retries;
} Peer_Burst;

/*
 * @brief Decoded REPORT reply.
 */
typedef struct {
    uint32_t acked;
    uint32_t pending;
    uint32_t failed;
    uint8_t heard;
    uint8_t lastLen;
    uint16_t lastSum;
} Peer_Report;

/*
 * @brief Test frames received since the last Peer_Send.
 */
typedef struct {
    volatile uint32_t count;
    volatile uint32_t seqMask; /* Bit n: sequence number n arrived */
    uint8_t frame[WHAL_IEEE802154_FRAME_MAX]; /* Last frame */
    size_t len;
    int8_t rssi;
    uint8_t lqi;
    bool ackFramePending;
} Peer_RxLog;

extern Peer_RxLog g_peerRx;
extern const Peer_Addr g_peerBoardShort;
extern const Peer_Addr g_peerBoardExt;
extern const Peer_Addr g_peerShort;
extern const Peer_Addr g_peerExt;

/* True once the peer has answered. */
extern bool g_peerFound;

/*
 * @brief Reinitialize the test board's radio with the receiver on and put the
 * peer back to its default configuration.
 *
 * @retval true  Both sides are ready.
 * @retval false The radio returned an error or the peer did not answer.
 */
bool Peer_Reset(void);

/*
 * @brief Set the peer's promiscuous mode and clear what it has heard.
 *
 * @param promiscuous true to receive every frame and send no ACKs.
 *
 * @retval true  Peer configured.
 * @retval false The peer did not answer or reported an error.
 */
bool Peer_Config(bool promiscuous);

/*
 * @brief Clear g_peerRx and make the peer transmit.
 *
 * @param burst Frames to transmit.
 *
 * @retval true  The peer accepted the command.
 * @retval false The peer did not answer or reported an error.
 */
bool Peer_Send(const Peer_Burst *burst);

/*
 * @brief Wait for the peer to finish transmitting and get its report.
 *
 * @param report Output for the report.
 *
 * @retval true  Report received.
 * @retval false The peer did not answer.
 */
bool Peer_GetReport(Peer_Report *report);

/*
 * @brief Write a MAC header with sequence number 0 on PEER_PAN_ID.
 *
 * @param frame Output, at least 23 bytes.
 * @param fcf   Frame control field without the addressing modes.
 * @param dst   Destination address.
 * @param src   Source address.
 *
 * @return Header length.
 */
size_t Peer_PutHeader(uint8_t *frame, uint16_t fcf, const Peer_Addr *dst,
                      const Peer_Addr *src);

#endif /* IEEE802154_PEER_H */
