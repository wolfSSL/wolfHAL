/* test_esp32c6_ieee802154_peer.c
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
#include <stdbool.h>
#include <wolfHAL/wolfHAL.h>
#include <wolfHAL/ieee802154/ieee802154.h>
#include "wolfHAL_board.h"
#include "test.h"
#include "ieee802154_peer.h"

#define FIRST_UNSUPPORTED_TYPE 4
#define LAST_UNSUPPORTED_TYPE  7
#define MULTIPURPOSE_TYPE      5
#define FRAME_COUNT            3
#define FRAME_RETRIES          7

/* The receiver keeps working after frames of types the MAC does not process. */
static void Test_Esp32c6_Ieee802154Peer_UnsupportedTypes(void)
{
    uint8_t unsupported[] = {
        0x00, 0x00, 0x00, (uint8_t)PEER_PAN_ID, (uint8_t)(PEER_PAN_ID >> 8),
        (uint8_t)PEER_BOARD_ADDR, (uint8_t)(PEER_BOARD_ADDR >> 8), 'w', 'h',
    };
    uint8_t data[16] = { 0 };
    Peer_Burst burst = {
        .frame = unsupported,
        .frameLen = sizeof(unsupported),
        .len = sizeof(unsupported),
        .count = FRAME_COUNT,
    };
    Peer_Burst dataBurst = {
        .frame = data,
        .frameLen = Peer_PutHeader(data, PEER_FCF_DATA | PEER_FCF_PAN_COMP |
                                   PEER_FCF_ACK_REQ, &g_peerBoardShort,
                                   &g_peerShort),
        .len = sizeof(data),
        .count = FRAME_COUNT,
        .retries = FRAME_RETRIES,
    };
    Peer_Report report;

    if (!g_peerFound) {
        WHAL_SKIP();
    }

    for (uint8_t type = FIRST_UNSUPPORTED_TYPE; type <= LAST_UNSUPPORTED_TYPE;
         type++) {
        for (int promiscuous = 0; promiscuous <= 1; promiscuous++) {
            whal_Ieee802154_AttrVal val = { .u8 = (uint8_t)promiscuous };

            WHAL_ASSERT_EQ(Peer_Reset(), true);
            WHAL_ASSERT_EQ(whal_Ieee802154_SetAttr(
                               BOARD_IEEE802154_DEV,
                               WHAL_IEEE802154_ATTR_PROMISCUOUS, &val),
                           WHAL_SUCCESS);

            unsupported[0] = PEER_FCF_ACK_REQ | type;
            WHAL_ASSERT_EQ(Peer_Send(&burst), true);
            WHAL_ASSERT_EQ(Peer_GetReport(&report), true);
            WHAL_ASSERT_EQ(report.failed, 0);
            whal_Test_Printf("  type %d, promiscuous %d: %d of %d received\n",
                             type, promiscuous, (int)g_peerRx.count,
                             FRAME_COUNT);
            if (promiscuous || type == MULTIPURPOSE_TYPE) {
                WHAL_ASSERT_EQ(g_peerRx.count > 0, true);
            }

            val.u8 = 0;
            WHAL_ASSERT_EQ(whal_Ieee802154_SetAttr(
                               BOARD_IEEE802154_DEV,
                               WHAL_IEEE802154_ATTR_PROMISCUOUS, &val),
                           WHAL_SUCCESS);
            WHAL_ASSERT_EQ(Peer_Send(&dataBurst), true);
            WHAL_ASSERT_EQ(Peer_GetReport(&report), true);
            WHAL_ASSERT_EQ(report.acked, WHAL_BITMASK(FRAME_COUNT));
            WHAL_ASSERT_EQ(g_peerRx.seqMask, WHAL_BITMASK(FRAME_COUNT));
        }
    }
}

void whal_Test_Ieee802154_Peer_Platform(void)
{
    WHAL_TEST_SUITE_START("ieee802154_peer_platform");
    WHAL_TEST(Test_Esp32c6_Ieee802154Peer_UnsupportedTypes);
    WHAL_TEST_SUITE_END();

    Board_Ieee802154SetCallbacks(NULL, NULL);
}
