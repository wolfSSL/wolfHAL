/* test_can_loopback.c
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
#include <stddef.h>
#include <wolfHAL/wolfHAL.h>
#include "wolfHAL_board.h"
#include "test.h"

/*
 * Generic CAN loopback test.
 *
 * Requires BOARD_CAN_DEV configured in a loopback mode, with acceptance
 * filters that pass every standard and extended identifier.
 */

#define TEST_CAN_RECV_MS  100

static whal_Error RecvWait(whal_Can_Frame *frame)
{
    whal_Error err;
    int i;

    for (i = 0; i < TEST_CAN_RECV_MS; i++) {
        err = whal_Can_Recv(BOARD_CAN_DEV, frame);
        if (err != WHAL_ENOTREADY)
            return err;
        Board_WaitMs(1);
    }

    return WHAL_ETIMEOUT;
}

static void Drain(void)
{
    whal_Can_Frame frame;

    while (whal_Can_Recv(BOARD_CAN_DEV, &frame) == WHAL_SUCCESS)
        ;
}

static void FillData(whal_Can_Frame *frame, uint8_t seed)
{
    uint8_t i;

    for (i = 0; i < frame->len; i++)
        frame->data[i] = (uint8_t)(seed + i);
}

static void Test_CanLoopback_Api(void)
{
    WHAL_ASSERT_EQ(whal_Can_Send(BOARD_CAN_DEV, NULL), WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Can_Recv(BOARD_CAN_DEV, NULL), WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Can_GetState(BOARD_CAN_DEV, NULL, NULL, NULL),
                   WHAL_SUCCESS);
}

static void Test_CanLoopback_RecvEmpty(void)
{
    whal_Can_Frame frame;

    Drain();
    WHAL_ASSERT_EQ(whal_Can_Recv(BOARD_CAN_DEV, &frame), WHAL_ENOTREADY);
}

static void Test_CanLoopback_Std(void)
{
    whal_Can_Frame tx = { .id = 0x123, .len = 8 };
    whal_Can_Frame rx = {0};

    FillData(&tx, 0x10);
    Drain();

    WHAL_ASSERT_EQ(whal_Can_Send(BOARD_CAN_DEV, &tx), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(RecvWait(&rx), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(rx.id, tx.id);
    WHAL_ASSERT_EQ(rx.flags, tx.flags);
    WHAL_ASSERT_EQ(rx.len, tx.len);
    WHAL_ASSERT_MEM_EQ(rx.data, tx.data, tx.len);
}

static void Test_CanLoopback_Ext(void)
{
    whal_Can_Frame tx = { .id = 0x1ABCDE01, .flags = WHAL_CAN_FLAG_EXT,
                          .len = 5 };
    whal_Can_Frame rx = {0};

    FillData(&tx, 0x40);
    Drain();

    WHAL_ASSERT_EQ(whal_Can_Send(BOARD_CAN_DEV, &tx), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(RecvWait(&rx), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(rx.id, tx.id);
    WHAL_ASSERT_EQ(rx.flags, tx.flags);
    WHAL_ASSERT_EQ(rx.len, tx.len);
    WHAL_ASSERT_MEM_EQ(rx.data, tx.data, tx.len);
}

static void Test_CanLoopback_ZeroLen(void)
{
    whal_Can_Frame tx = { .id = WHAL_CAN_STD_ID_MAX };
    whal_Can_Frame rx = { .len = 0xFF };

    Drain();

    WHAL_ASSERT_EQ(whal_Can_Send(BOARD_CAN_DEV, &tx), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(RecvWait(&rx), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(rx.id, tx.id);
    WHAL_ASSERT_EQ(rx.flags, tx.flags);
    WHAL_ASSERT_EQ(rx.len, 0);
}

static void Test_CanLoopback_Rtr(void)
{
    whal_Can_Frame tx = { .id = 0x321, .flags = WHAL_CAN_FLAG_RTR, .len = 4 };
    whal_Can_Frame rx = {0};

    Drain();

    WHAL_ASSERT_EQ(whal_Can_Send(BOARD_CAN_DEV, &tx), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(RecvWait(&rx), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(rx.id, tx.id);
    WHAL_ASSERT_EQ(rx.flags, tx.flags);
    WHAL_ASSERT_EQ(rx.len, tx.len);
}

static void Test_CanLoopback_Order(void)
{
    whal_Can_Frame tx = { .id = 0x200, .len = 1 };
    whal_Can_Frame rx;
    uint8_t i;

    Drain();

    for (i = 0; i < 3; i++) {
        tx.id = 0x200 + i;
        tx.data[0] = i;
        WHAL_ASSERT_EQ(whal_Can_Send(BOARD_CAN_DEV, &tx), WHAL_SUCCESS);
    }

    for (i = 0; i < 3; i++) {
        WHAL_ASSERT_EQ(RecvWait(&rx), WHAL_SUCCESS);
        WHAL_ASSERT_EQ(rx.id, 0x200 + i);
        WHAL_ASSERT_EQ(rx.len, 1);
        WHAL_ASSERT_EQ(rx.data[0], i);
    }
}

#ifdef WHAL_CFG_CAN_FD
static void Test_CanLoopback_FdLen(uint8_t len, uint8_t flags)
{
    whal_Can_Frame tx = { .id = 0x456, .flags = flags, .len = len };
    whal_Can_Frame rx = {0};
    whal_Error err;

    FillData(&tx, len);
    Drain();

    err = whal_Can_Send(BOARD_CAN_DEV, &tx);
    if (err == WHAL_ENOTSUP)
        WHAL_SKIP();

    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(RecvWait(&rx), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(rx.id, tx.id);
    WHAL_ASSERT_EQ(rx.flags, tx.flags);
    WHAL_ASSERT_EQ(rx.len, tx.len);
    WHAL_ASSERT_MEM_EQ(rx.data, tx.data, tx.len);
}

static void Test_CanLoopback_Fd12(void)
{
    Test_CanLoopback_FdLen(12, WHAL_CAN_FLAG_FD);
}

static void Test_CanLoopback_Fd64(void)
{
    Test_CanLoopback_FdLen(64, WHAL_CAN_FLAG_FD);
}

static void Test_CanLoopback_Fd64Brs(void)
{
    Test_CanLoopback_FdLen(64, WHAL_CAN_FLAG_FD | WHAL_CAN_FLAG_BRS);
}
#endif /* WHAL_CFG_CAN_FD */

static void Test_CanLoopback_State(void)
{
    uint8_t state = 0xFF;

    WHAL_ASSERT_EQ(whal_Can_GetState(BOARD_CAN_DEV, &state, NULL, NULL),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(state, WHAL_CAN_STATE_ERROR_ACTIVE);
}

void whal_Test_Can_Loopback(void)
{
    WHAL_TEST_SUITE_START("can_loopback");
    WHAL_TEST(Test_CanLoopback_Api);
    WHAL_TEST(Test_CanLoopback_RecvEmpty);
    WHAL_TEST(Test_CanLoopback_Std);
    WHAL_TEST(Test_CanLoopback_Ext);
    WHAL_TEST(Test_CanLoopback_ZeroLen);
    WHAL_TEST(Test_CanLoopback_Rtr);
    WHAL_TEST(Test_CanLoopback_Order);
#ifdef WHAL_CFG_CAN_FD
    WHAL_TEST(Test_CanLoopback_Fd12);
    WHAL_TEST(Test_CanLoopback_Fd64);
    WHAL_TEST(Test_CanLoopback_Fd64Brs);
#endif
    WHAL_TEST(Test_CanLoopback_State);
    WHAL_TEST_SUITE_END();
}
