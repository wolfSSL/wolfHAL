/* test_esp32c6_usb_uart.c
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
#include "wolfHAL_board.h"
#include "test.h"

/*
 * Manual test: watch the USB serial port while it runs. It prints an empty
 * line, then lines of repeating digits ending in '|', half a second apart.
 * Counting the '|' and the newline they are 63, 64, 65, 127, 128 and 129 bytes
 * long. Every line must appear whole, without waiting for the next one.
 *
 * Not in the default TESTS; build with TESTS=usb_uart.
 */

#define USB_UART_MESSAGE_GAP_MS      500
#define USB_UART_MESSAGE_MAX         129

static void Test_Esp32c6UsbUart_PacketBoundaries(void)
{
    static const size_t sizes[] = {1, 63, 64, 65, 127, 128, 129};
    uint8_t msg[USB_UART_MESSAGE_MAX];
    whal_Error err = WHAL_SUCCESS;

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        size_t sz = sizes[i];
        whal_Error sendErr;

        for (size_t j = 0; j < sz; j++)
            msg[j] = (uint8_t)('0' + j % 10);
        if (sz > 1)
            msg[sz - 2] = '|';
        msg[sz - 1] = '\n';

        Board_WaitMs(USB_UART_MESSAGE_GAP_MS);
        sendErr = whal_Uart_Send(BOARD_USB_SERIAL_DEV, msg, sz);
        if (!err)
            err = sendErr;
    }
    Board_WaitMs(USB_UART_MESSAGE_GAP_MS);

    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);
}

void whal_Test_UsbUart_Platform(void)
{
    WHAL_TEST_SUITE_START("usb_uart_platform");
    WHAL_TEST(Test_Esp32c6UsbUart_PacketBoundaries);
    WHAL_TEST_SUITE_END();
}
