/* imx_uart.h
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

#ifndef WHAL_IMX_UART_H
#define WHAL_IMX_UART_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/uart/uart.h>
#include <wolfHAL/timeout.h>
/*
 * @file imx_uart.h
 * @brief NXP i.MX UART driver - polled variant.
 *
 * The UART block of the i.MX6, i.MX7 and i.MX8M families (URXD, UTXD,
 * UCR1-4, UFCR, USR1-2, UBIR, UBMR, UTS). Not the LPUART of the i.MX8QM,
 * i.MX8QXP, i.MX9x and i.MX RT parts.
 *
 * The board selects and enables the UART module clock and muxes the pads.
 */

/*
 * @brief UFCR RFDIV values: the module clock divider that gives the
 * reference clock (ref_clk).
 */
#define WHAL_IMX_UART_RFDIV_1 5
#define WHAL_IMX_UART_RFDIV_2 4
#define WHAL_IMX_UART_RFDIV_3 3
#define WHAL_IMX_UART_RFDIV_4 2
#define WHAL_IMX_UART_RFDIV_5 1
#define WHAL_IMX_UART_RFDIV_6 0
#define WHAL_IMX_UART_RFDIV_7 6

/*
 * @brief UBIR value used with WHAL_IMX_UART_UBMR.
 */
#define WHAL_IMX_UART_UBIR 15

/*
 * @brief UBMR value for UBIR 15, rounded: round(ref_clk / baud) - 1.
 *
 * baud = ref_clk / (16 * (UBMR + 1) / (UBIR + 1)), so with UBIR 15,
 * baud = ref_clk / (UBMR + 1).
 */
#define WHAL_IMX_UART_UBMR(refClk, baud) \
    ((uint32_t)((((uint64_t)(refClk) * 2) / (baud) + 1) / 2) - 1)

/*
 * @brief UCR2 frame format bits.
 */
#define WHAL_IMX_UART_FORMAT_WS   (1UL << 5) /* 8 data bits (else 7) */
#define WHAL_IMX_UART_FORMAT_STPB (1UL << 6) /* two stop bits */
#define WHAL_IMX_UART_FORMAT_PROE (1UL << 7) /* odd parity (else even) */
#define WHAL_IMX_UART_FORMAT_PREN (1UL << 8) /* parity on */

/*
 * @brief Default frame format: 8 data bits, no parity, 1 stop bit.
 */
#define WHAL_IMX_UART_FORMAT_8N1 WHAL_IMX_UART_FORMAT_WS

/* Polled UART */

/*
 * @brief Polled UART configuration.
 *
 * rfdiv is a WHAL_IMX_UART_RFDIV_n value. ubir and ubmr set the baud from
 * ref_clk = module clock / n, e.g. WHAL_IMX_UART_UBIR and
 * WHAL_IMX_UART_UBMR(refClk, baud). format is WHAL_IMX_UART_FORMAT_* bits.
 */
typedef struct whal_Imx_Uart_Cfg {
    uint32_t rfdiv;
    uint32_t ubir;
    uint32_t ubmr;
    uint32_t format;
    whal_Timeout *timeout;
} whal_Imx_Uart_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU
 * from the WHAL_CFG_IMX_UART_DEV initializer in wolfHAL_board.h.
 */
#ifdef WHAL_CFG_IMX_UART_SINGLE_INSTANCE
extern const whal_Uart whal_Imx_Uart_Dev;
#endif

#ifndef WHAL_CFG_IMX_UART_DIRECT_API_MAPPING
/*
 * @brief Polled UART driver. Implements Init, Deinit, Send, Recv.
 */
extern const whal_UartDriver whal_Imx_Uart_Driver;

/*
 * @brief Initialize the i.MX UART.
 *
 * @param uartDev UART device instance.
 *
 * If the UART is on with the transmitter enabled, queued bytes go out
 * first. Then the UART is reset and set up from the configuration.
 *
 * @retval WHAL_SUCCESS  Initialization completed.
 * @retval WHAL_EINVAL   Invalid arguments, or rfdiv / ubir / ubmr out of
 *                       range.
 * @retval WHAL_ETIMEOUT The transmitter did not drain, or the reset did not
 *                       complete (no module clock).
 */
whal_Error whal_Imx_Uart_Init(whal_Uart *uartDev);

/*
 * @brief Deinitialize the i.MX UART.
 *
 * @param uartDev UART device instance.
 *
 * Waits for queued bytes to go out, then turns the UART off and resets it.
 *
 * @retval WHAL_SUCCESS  Deinit completed.
 * @retval WHAL_EINVAL   Invalid arguments.
 * @retval WHAL_ETIMEOUT The transmitter did not drain, or the reset did not
 *                       complete.
 */
whal_Error whal_Imx_Uart_Deinit(whal_Uart *uartDev);

/*
 * @brief Transmit a buffer over UART (blocking, polled).
 *
 * Bytes are sent as they are; no '\n' to "\r\n" change is made.
 *
 * @param uartDev UART device instance.
 * @param data    Buffer to transmit.
 * @param dataSz  Number of bytes to transmit.
 *
 * @retval WHAL_SUCCESS  All bytes transmitted.
 * @retval WHAL_EINVAL   Invalid arguments.
 * @retval WHAL_ETIMEOUT The TX FIFO did not drain in time.
 */
whal_Error whal_Imx_Uart_Send(whal_Uart *uartDev, const void *data, size_t dataSz);

/*
 * @brief Receive a buffer over UART (blocking, polled).
 *
 * @param uartDev UART device instance.
 * @param data    Receive buffer.
 * @param dataSz  Number of bytes to receive.
 *
 * @retval WHAL_SUCCESS   All bytes received.
 * @retval WHAL_EINVAL    Invalid arguments.
 * @retval WHAL_ETIMEOUT  No byte came in time.
 * @retval WHAL_EHARDWARE An overrun, break, parity or framing error was
 *                        detected. The bad byte is dropped.
 */
whal_Error whal_Imx_Uart_Recv(whal_Uart *uartDev, void *data, size_t dataSz);
#endif /* !WHAL_CFG_IMX_UART_DIRECT_API_MAPPING */

#endif /* WHAL_IMX_UART_H */
