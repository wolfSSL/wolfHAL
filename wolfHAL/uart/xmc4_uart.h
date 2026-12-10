/* xmc4_uart.h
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

#ifndef WHAL_XMC4_UART_H
#define WHAL_XMC4_UART_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/uart/uart.h>
#include <wolfHAL/timeout.h>

/*
 * @file xmc4_uart.h
 * @brief Infineon XMC4000 USIC channel in ASC (UART) mode, 8N1, polled.
 *
 * The device base is the USIC channel (for example 0x40030000 for USIC0
 * CH0). The board ungates and releases the USIC module from reset and
 * routes the pins before Init. The baud rate generator uses the fractional
 * divider with 16x oversampling (XMC4700 RM 17.2.3).
 */

/*
 * @brief Receive input stage selection, DXnCR.DSEL (RM Table 17-20).
 */
#define WHAL_XMC4_UART_DX0A 0
#define WHAL_XMC4_UART_DX0B 1
#define WHAL_XMC4_UART_DX0C 2
#define WHAL_XMC4_UART_DX0D 3

typedef struct whal_Xmc4_Uart_Cfg {
    uint32_t clockHz;      /* fPERIPH feeding the USIC */
    uint32_t baud;
    uint8_t rxSel;         /* WHAL_XMC4_UART_DX0x for the RX pin */
    whal_Timeout *timeout;
} whal_Xmc4_Uart_Cfg;

#ifdef WHAL_CFG_XMC4_UART_SINGLE_INSTANCE
/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_XMC4_UART_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Uart whal_Xmc4_Uart_Dev;
#endif

#ifndef WHAL_CFG_XMC4_UART_DIRECT_API_MAPPING
/*
 * @brief Driver instance for XMC4 USIC UART.
 */
extern const whal_UartDriver whal_Xmc4_Uart_Driver;

/*
 * @brief Switch the channel on and start ASC mode.
 *
 * @retval WHAL_SUCCESS Channel running.
 * @retval WHAL_EINVAL  Null device or configuration, or baud rate out of
 *                      range for the clock.
 */
whal_Error whal_Xmc4_Uart_Init(whal_Uart *uartDev);
/*
 * @brief Stop the channel and switch its module clock off.
 *
 * @retval WHAL_SUCCESS Always, for a valid device.
 */
whal_Error whal_Xmc4_Uart_Deinit(whal_Uart *uartDev);
/*
 * @brief Transmit bytes, waiting for each one to leave the buffer.
 *
 * @retval WHAL_SUCCESS  All bytes sent.
 * @retval WHAL_ETIMEOUT The transmit buffer stayed busy.
 */
whal_Error whal_Xmc4_Uart_Send(whal_Uart *uartDev, const void *data,
                               size_t dataSz);
/*
 * @brief Receive bytes.
 *
 * @retval WHAL_SUCCESS   All bytes received.
 * @retval WHAL_ETIMEOUT  No byte arrived in time.
 * @retval WHAL_EHARDWARE A received frame had a bad stop bit.
 */
whal_Error whal_Xmc4_Uart_Recv(whal_Uart *uartDev, void *data,
                               size_t dataSz);
#endif /* !WHAL_CFG_XMC4_UART_DIRECT_API_MAPPING */

#endif /* WHAL_XMC4_UART_H */
