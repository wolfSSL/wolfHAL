/* psoc5lp_uart.h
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

#ifndef WHAL_PSOC5LP_UART_H
#define WHAL_PSOC5LP_UART_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/uart/uart.h>
#include <wolfHAL/timeout.h>
#include <wolfHAL/misc/psoc5lp_udb.h>

/*
 * @file psoc5lp_uart.h
 * @brief PSoC 5LP UART built in the UDB array, 8N1, polled.
 *
 * The PSoC 5LP has no fixed-function UART. A UART is placed in the UDB
 * array by the PSoC Creator fitter, whose image the board loads with
 * whal_Psoc5lp_Udb_Load() (wolfHAL/misc/psoc5lp_udb.h). Init then makes
 * the UART's start-up writes to its UDB working registers, and Deinit its
 * stop writes, leaving the rest of the array running. The baud rate is the
 * digital clock divider that clocks the UDBs, at 8x oversampling.
 *
 * Before loading the image the board starts that divider, removes power from
 * the UDBs (whal_Psoc5lp_Clock_DisableUdb()), as configuring them powered
 * sends stray bytes, and sets the RX pin as an input. After Init it powers the
 * UDBs (whal_Psoc5lp_Clock_EnableUdb()), then hands them the TX pin. To stop,
 * it calls Deinit and whal_Psoc5lp_Udb_Stop(), releases the pins, then removes
 * power. A pin released while the UDBs run reads low, and the start bit they
 * see arrives as a stray byte after the next Init.
 */

/*
 * @brief UDB working registers of the placed UART, from the fitter.
 */
typedef struct {
    uintptr_t txStatus;  /* TX status register */
    uintptr_t txFifo;    /* TX datapath FIFO 0 */
    uintptr_t rxStatus;  /* RX status register */
    uintptr_t rxFifo;    /* RX datapath FIFO 0 */
} whal_Psoc5lp_Uart_Regs;

typedef struct whal_Psoc5lp_Uart_Cfg {
    const whal_Psoc5lp_UdbWrite *start; /* Start-up register writes */
    size_t startCount;
    const whal_Psoc5lp_UdbWrite *stop;  /* Stop register writes */
    size_t stopCount;
    whal_Psoc5lp_Uart_Regs regs;
    whal_Timeout *timeout;
} whal_Psoc5lp_Uart_Cfg;

#ifndef WHAL_CFG_PSOC5LP_UART_DIRECT_API_MAPPING
/*
 * @brief Driver instance for the PSoC 5LP UDB UART.
 */
extern const whal_UartDriver whal_Psoc5lp_Uart_Driver;

/*
 * @brief Start the UART in the loaded UDB configuration.
 *
 * @retval WHAL_SUCCESS UART running.
 * @retval WHAL_EINVAL  Null device or configuration.
 */
whal_Error whal_Psoc5lp_Uart_Init(whal_Uart *uartDev);
/*
 * @brief Stop the UART, leaving the other UDBs running.
 *
 * @retval WHAL_SUCCESS UART stopped.
 * @retval WHAL_EINVAL  Null device or configuration.
 */
whal_Error whal_Psoc5lp_Uart_Deinit(whal_Uart *uartDev);
/*
 * @brief Send bytes, waiting for the last one to leave the shifter.
 *
 * @retval WHAL_SUCCESS  All bytes sent.
 * @retval WHAL_EINVAL   Null device, configuration or data.
 * @retval WHAL_ETIMEOUT The FIFO did not accept a byte, or the last byte
 *                       was not sent in time.
 */
whal_Error whal_Psoc5lp_Uart_Send(whal_Uart *uartDev, const void *data,
                                  size_t dataSz);
/*
 * @brief Receive bytes.
 *
 * @retval WHAL_SUCCESS   All bytes received.
 * @retval WHAL_EINVAL    Null device, configuration or data.
 * @retval WHAL_ETIMEOUT  No byte arrived in time.
 * @retval WHAL_EHARDWARE Framing, parity, break or overrun, on a byte or
 *                        while waiting for one.
 */
whal_Error whal_Psoc5lp_Uart_Recv(whal_Uart *uartDev, void *data,
                                  size_t dataSz);
/*
 * @brief Not supported.
 *
 * @retval WHAL_ENOTSUP Always.
 */
whal_Error whal_Psoc5lp_Uart_SendAsync(whal_Uart *uartDev, const void *data,
                                       size_t dataSz);
/*
 * @brief Not supported.
 *
 * @retval WHAL_ENOTSUP Always.
 */
whal_Error whal_Psoc5lp_Uart_RecvAsync(whal_Uart *uartDev, void *data,
                                       size_t dataSz);
#endif /* !WHAL_CFG_PSOC5LP_UART_DIRECT_API_MAPPING */

#endif /* WHAL_PSOC5LP_UART_H */
