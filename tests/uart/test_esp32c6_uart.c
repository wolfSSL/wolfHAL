/* test_esp32c6_uart.c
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

#include <wolfHAL/wolfHAL.h>
#include <wolfHAL/uart/esp32c6_uart.h>
#include "wolfHAL_board.h"
#include "test.h"

#define UART_CONF0_SYNC_REG     0x0020
#define UART_LOOPBACK_Msk       (1UL << 12)
#define UART_REG_UPDATE_REG     0x0098
#define UART_REG_UPDATE_Msk     (1UL << 0)

#define LOOPBACK_SZ             120

static whal_Error SetLoopback(size_t value)
{
    whal_Reg32_Update(g_whalUart.base, UART_CONF0_SYNC_REG, UART_LOOPBACK_Msk,
                      value);
    whal_Reg32_Write(g_whalUart.base, UART_REG_UPDATE_REG, UART_REG_UPDATE_Msk);

    return whal_Reg32_ReadPoll(g_whalUart.base, UART_REG_UPDATE_REG,
                               UART_REG_UPDATE_Msk, 0, &g_whalTimeout);
}

static void Test_Esp32c6Uart_Loopback(void)
{
    uint8_t tx[LOOPBACK_SZ];
    uint8_t rx[LOOPBACK_SZ];
    whal_Error loopErr;
    whal_Error sendErr;
    whal_Error recvErr;
    whal_Error restoreErr;
    whal_Error initErr;
#ifndef WHAL_CFG_NO_TIMEOUT
    whal_Error emptyErr;
    uint8_t extra;
#endif
    size_t mismatches = 0;

    /* Every data bit toggles, with no control characters on the console. */
    for (size_t i = 0; i < LOOPBACK_SZ; i++) {
        tx[i] = (uint8_t)(0x20 + (i & 0x3F) + ((i & 0x40) << 1));
        rx[i] = 0;
    }

    loopErr = SetLoopback(UART_LOOPBACK_Msk);
    sendErr = whal_Uart_Send(&g_whalUart, tx, LOOPBACK_SZ);
    recvErr = whal_Uart_Recv(&g_whalUart, rx, LOOPBACK_SZ);
#ifndef WHAL_CFG_NO_TIMEOUT
    emptyErr = whal_Uart_Recv(&g_whalUart, &extra, 1);
#endif
    restoreErr = SetLoopback(0);
    initErr = whal_Uart_Init(&g_whalUart);

    for (size_t i = 0; i < LOOPBACK_SZ; i++) {
        if (rx[i] != tx[i])
            mismatches++;
    }

    WHAL_ASSERT_EQ(loopErr, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(sendErr, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(recvErr, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(restoreErr, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(initErr, WHAL_SUCCESS);
    WHAL_ASSERT_EQ(mismatches, 0);
#ifndef WHAL_CFG_NO_TIMEOUT
    WHAL_ASSERT_EQ(emptyErr, WHAL_ETIMEOUT);
#endif
}

void whal_Test_Uart_Platform(void)
{
    WHAL_TEST_SUITE_START("uart_platform");
    WHAL_TEST(Test_Esp32c6Uart_Loopback);
    WHAL_TEST_SUITE_END();
}
